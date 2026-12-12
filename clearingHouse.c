#include "clearingHouse.h"
#include "types.h"
#include "mercado.h"
#include "logger.h"
#include "supervisor.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <errno.h>
#define ESPERA_SALDO 2
#define RECURSO_OK        0
#define RECURSO_ABORTADO  1
#define RECURSO_TIMEOUT   2
#define RECURSO_ERRO 3

/*tenta ficar com um recurso(saldo ou carteira) esperando se outro trader a tiver
OK significa que ja pode ter acesso ao recurso
Abortado significa que o supervisor escolheu este como vitima num deadlock
TIMEOUT significa que acabou o tempo.
No fim nada fica locked, quem diz de quem é o recurso é o dono e nao o mutex.*/

static int adquirirRecurso(int executorId, int *donoRecurso, pthread_mutex_t *lock, pthread_cond_t *cond, const struct timespec *prazo) {
    //Protege o acesso ao dono do recurso
    pthread_mutex_lock(lock);
    //Verifica se o resurso tem um dono (!= -1) e se esse dono nao é a propria thread que pede para o adiquirir
    while(*donoRecurso != -1 && *donoRecurso != executorId){
        //Apaga-se a espera antiga e pede-se uma nova pq o dono pode mudar durante a espera. E a matriz mostra sempre o verdadeiro dono
        supervisorClearWait(executorId);
        supervisorRegisterWait(executorId, *donoRecurso);

        //Liberta o lock enquanto dorme para o dono conseguir libertar o recurso, e depois volta a tranca-lo ao acordar
        int espera = pthread_cond_timedwait(cond,lock,prazo);

        //Verifica se a thread foi acordada pela supervisora por ter sido escolhida como vitima
        if(supervisorShouldAbort(executorId)){
            //Apaga as dependências do trader
            supervisorClearWait(executorId);
            //Liberta o mutex
            pthread_mutex_unlock(lock);
            return RECURSO_ABORTADO;
        }

        //Verifica se existiram erros na espera
        if (espera != 0 && espera != ETIMEDOUT) {
            supervisorClearWait(executorId);
            pthread_mutex_unlock(lock);
            return RECURSO_ERRO;
        }

        //Verifica se O prazo terminou e o recurso continua ocupado por outro trader.
        if (espera == ETIMEDOUT && *donoRecurso != -1 && *donoRecurso != executorId) {
            supervisorClearWait(executorId);
            pthread_mutex_unlock(lock);
            return RECURSO_TIMEOUT;
        }
    }

    //Mesmo que o recurso esteja livre, não o adquirimos se houver pedido de abort.
    if (supervisorShouldAbort(executorId)) {
        supervisorClearWait(executorId);
        pthread_mutex_unlock(lock);
        return RECURSO_ABORTADO;
    }

    //Marca o recurso como adquirido
    *donoRecurso = executorId;
    //Faz clear wait porque como já tem o recurso não precisa mais de esperar.
    supervisorClearWait(executorId);
    //Liberta o mutex
    pthread_mutex_unlock(lock);
    return RECURSO_OK;
}


static void libertarRecurso(int executorId, int *donoRecurso, pthread_mutex_t *lock, pthread_cond_t *cond) {
    //Bloqueia o mutex
    pthread_mutex_lock(lock);

    //Verifica quem é o dono, pois o recuros só pode ser libertado se pertencer ao trader
    if (*donoRecurso == executorId) {
        //Liberta o recurso
        *donoRecurso = -1;
        //Acorda os outros traders que estejam à espera desta variável de condição
        pthread_cond_broadcast(cond);
    }

    //Liberta o mutex
    pthread_mutex_unlock(lock);
}

//Esta função devolve ao comprador o dinheiro que tinha sido reservado
static void devolverReserva(Conta *buyer, long valor) {
    //Bloqueia o saldo para que não seja alterado simultaneamente por outras threads
    pthread_mutex_lock(&buyer->lockSaldo);

    //Retira o dinheiro da reserva
    buyer->saldoReservado -= valor;
    //Devolve o dinheiro ao saldo livre
    buyer->saldoLivre += valor;

    //Acorda as threads que estejam à espera que esta conta tenha saldo
    pthread_cond_broadcast(&buyer->condSaldo);
    //Liberta o mutex
    pthread_mutex_unlock(&buyer->lockSaldo);
}


int completeTransfer(int executorId, int buyerId, int sellerId, int acaoId, int qnt, long valor){
    // Valida os IDs da contas
    if (buyerId < 0 || buyerId >= NUM_TRADERS ||
        sellerId < 0 || sellerId >= NUM_TRADERS||
        executorId < 0 || executorId >= NUM_TRADERS) {

        writeLog("Transacao rejeitada: ID de conta invalido.");
        return 1;
    }

    // Impede que hajam transações entre a mesma conta
    if (buyerId == sellerId) {
        writeLog("A trade deve ser feita entre contas diferentes.");
        return 1;
    }

    //Valida a ação, a quantidade e o valor
    if (acaoId < 0 || acaoId >= NUM_ACOES ||
        qnt <= 0 || valor <= 0) {

        writeLog("Transacao rejeitada: parametros invalidos.");
        return 1;
    }

    
    //Garante e reserva o dinheiro antes de tudo o resto, porque o dinheiro é o unico recurso pelo qual pode ter que esperar.
    Conta *buyer=&mercado.contas[buyerId];
    Conta *seller=&mercado.contas[sellerId]; 
    int dinheiroReservado = 0;

    //Flags que indicam quais recursos foram adquiridos.
    int saldoBuyerAdquirido = 0;
    int carteiraBuyerAdquirida = 0;
    int saldoSellerAdquirido = 0;
    int carteiraSellerAdquirida = 0;

    //Guarda o resultado final da transação
    int codigoRetorno = 1;
    //Guarda a razão pela qual a transação foi cancelada
    const char *motivoRollback = NULL;
    //Guarda o limite de tempo entre esperas
    struct timespec prazo;

    //Prepara o primeiro prazo de espera
    //clock_gettime() obtém o tempo atual do sistema
    if (clock_gettime(CLOCK_REALTIME, &prazo) != 0) {
        writeLog("Erro ao obter a hora para controlar o timeout.");
        return 1;
    }

    //Adiciona dois segundos ao tempo atual, este prazo será utilizado para limitar a espera por saldo
    prazo.tv_sec += ESPERA_SALDO;
    //Espera até o comprador ter dinheiro suficiente
    pthread_mutex_lock(&buyer->lockSaldo);
    //Verifica se o saldo livre do comprador é inferior ao valor da transação
    //Usa-se while e não if: ao acordar, outra thread pode ter gasto o dinheiro antes
    while(buyer->saldoLivre < valor){
        //Espera pela alteração do saldo
        int resultado = pthread_cond_timedwait(&buyer->condSaldo, &buyer->lockSaldo, &prazo);
        
        //Verifica se a supervisor pediu que abortasse a transação
       if (supervisorShouldAbort(executorId)) {
            pthread_mutex_unlock(&buyer->lockSaldo);
            supervisorClearWait(executorId);
            supervisorAcknowledgeAbort(executorId);

            writeLog("Transacao abortada enquanto aguardava saldo.");
            return 2;
        }

        //Verifica se o tempo terminou e o comprador continua sem dinheiro suficiente
        if (resultado == ETIMEDOUT && buyer->saldoLivre < valor) {
            pthread_mutex_unlock(&buyer->lockSaldo);
            writeLog("Transação cancelada por insuficiencia de saldo por parte do comprador.");
            return 1;
        }

        //Trata de outros erros
        if (resultado != 0 && resultado != ETIMEDOUT) {
            pthread_mutex_unlock(&buyer->lockSaldo);
            writeLog("Erro durante a espera pelo saldo.");
            return 1;
        }

    }

    // Verificar novamente antes de reservar.
    // Evita guardar saldo se existir pedido de abort pela supervisor
    if (supervisorShouldAbort(executorId)) {
        pthread_mutex_unlock(&buyer->lockSaldo);
        supervisorClearWait(executorId);
        supervisorAcknowledgeAbort(executorId);

        writeLog("Transacao abortada antes da reserva do dinheiro.");
        return 2;
    }
    
    //Guarda o saldo que é para não estar incluido em outras trades
    buyer->saldoLivre-= valor;
    buyer->saldoReservado+= valor;
    dinheiroReservado = 1;

    //Liberta o mutex
    pthread_mutex_unlock(&buyer->lockSaldo);
    // O prazo dos quatro recursos começa depois da reserva do dinheiro.
    if (clock_gettime(CLOCK_REALTIME, &prazo) != 0) {
        motivoRollback = "Erro ao obter a hora para controlar os recursos.";
        codigoRetorno = 1;
        //Se não conseguir obter a hora, já existe dinheiro reservado, por isso tem de fazer rollback
        goto rollback;
    }

    //Cria um novo limite de dois segundos
    prazo.tv_sec += ESPERA_SALDO;

    //Adquire o saldo do comprador
    int resultado = adquirirRecurso(executorId, &buyer->donoSaldo, &buyer->lockSaldo, &buyer->condDonoSaldo, &prazo);

    //Se não for possível adquirir o recurso, guarda o código de retorno e a razão pela falha
     if (resultado != RECURSO_OK) {
            codigoRetorno = (resultado == RECURSO_ABORTADO || resultado == RECURSO_TIMEOUT) ? 2 : 1;
            motivoRollback = "Falha ao adquirir o saldo do comprador.";
            goto rollback;
     }
    //Regista que foi adquirido o saldo do comprador
    saldoBuyerAdquirido = 1;

    //Adquire a carteira do comprador
    resultado = adquirirRecurso(executorId, &buyer->donoCarteira, &buyer->lockCarteira, &buyer->condDonoCarteira, &prazo);

    //Se não for possível adquirir o recurso, guarda o código de retorno e a razão pela falha
    if (resultado != RECURSO_OK) {
            codigoRetorno = (resultado == RECURSO_ABORTADO || resultado == RECURSO_TIMEOUT) ? 2 : 1;
            motivoRollback = "Falha ao adquirir a carteira do comprador.";
            goto rollback;
    }
    //Regista que foi adquirido o recurso com sucesso
    carteiraBuyerAdquirida = 1;

    //Adquire o saldo do vendedor
    resultado = adquirirRecurso(executorId, &seller->donoSaldo, &seller->lockSaldo, &seller->condDonoSaldo, &prazo);

    //Se não for possível adquirir o recurso, guarda o código de retorno e a razão pela falha
     if (resultado != RECURSO_OK) {
            codigoRetorno = (resultado == RECURSO_ABORTADO || resultado == RECURSO_TIMEOUT) ? 2 : 1;
            motivoRollback = "Falha ao adquirir o saldo do vendedor.";
            goto rollback;
    }
    //Regista que foi adquirido o recurso com sucesso
    saldoSellerAdquirido = 1;

    //Adquire a carteira do vendedor
    resultado = adquirirRecurso(executorId, &seller->donoCarteira, &seller->lockCarteira, &seller->condDonoCarteira, &prazo);

    //Se não for possível adquirir o recurso, guarda o código de retorno e a razão pela falha
    if (resultado != RECURSO_OK) {
        codigoRetorno = (resultado == RECURSO_ABORTADO || resultado == RECURSO_TIMEOUT) ? 2 : 1;
        motivoRollback = "Falha ao adquirir a carteira do vendedor.";
        goto rollback;
    }
    //Regista que foi adquirido o recurso com sucesso
    carteiraSellerAdquirida = 1;

    // Não começa a transferência se já existe pedido de abort.
    if (supervisorShouldAbort(executorId)) {
        codigoRetorno = 2;
        motivoRollback = "Transacao abortada antes da transferencia.";
        goto rollback;
    }

   //Bloqueia o mutex
    pthread_mutex_lock(&seller->lockCarteira);

    // Verifica se o vendedor tem ações suficientes.
    if (seller->carteira[acaoId] < qnt) {
        //Liberta o mutex
        pthread_mutex_unlock(&seller->lockCarteira);
        
        codigoRetorno = 1;
        motivoRollback = "Vendedor sem acoes suficientes.";
        goto rollback;
    }

    //Retira as ações da carteira do vendedor se o mesmo tiver ações suficientes
    seller->carteira[acaoId] -= qnt;

    //Liberta o mutex
    pthread_mutex_unlock(&seller->lockCarteira);

    // Transfere o dinheiro reservado para o vendedor.
    pthread_mutex_lock(&buyer->lockSaldo);
    //Retira o dinheiro da reserva
    buyer->saldoReservado -= valor;
    pthread_mutex_unlock(&buyer->lockSaldo);
    //Indica que já não existe dinheiro reservado que precisa de ser devolvido pelo rollback
    dinheiroReservado = 0;

    pthread_mutex_lock(&seller->lockSaldo);
    //O vendedor recebe o dinheiro
    seller->saldoLivre += valor;
    //Acorda as threads que estejam á espera que este vendedor tenha dinheiro
    pthread_cond_broadcast(&seller->condSaldo);
    pthread_mutex_unlock(&seller->lockSaldo);

    pthread_mutex_lock(&buyer->lockCarteira);
    //Transfere as ações para a carteira do comprador
    buyer->carteira[acaoId] += qnt;
    pthread_mutex_unlock(&buyer->lockCarteira);


    //Liberta os quatro recursos adquiridos
    libertarRecurso(executorId, &seller->donoCarteira, &seller->lockCarteira, &seller->condDonoCarteira);
    carteiraSellerAdquirida = 0;
 
    libertarRecurso( executorId, &seller->donoSaldo, &seller->lockSaldo, &seller->condDonoSaldo);
    saldoSellerAdquirido = 0;

    libertarRecurso(executorId, &buyer->donoCarteira, &buyer->lockCarteira, &buyer->condDonoCarteira);
    carteiraBuyerAdquirida = 0;

    libertarRecurso(executorId, &buyer->donoSaldo, &buyer->lockSaldo, &buyer->condDonoSaldo);
    saldoBuyerAdquirido = 0;

    //Verifica se existe um pedido de abort tardio
    if (supervisorShouldAbort(executorId)) {
        //Confirma à supervisor que o pedido foi tratado
        supervisorAcknowledgeAbort(executorId);
        writeLog("Pedido de abort recebido durante a transferencia; transacao concluida.");
    }
    //Regista a transação concluída no logger
    char msg[160];
    snprintf(msg, sizeof(msg), "A conta %d comprou %d acoes de %d a conta %d por %ld.%02ld euros.", buyerId, qnt, acaoId, sellerId, valor / 100, valor % 100);
    writeLog(msg);
    //Indica que a transação foi concluída com sucesso
    return 0;

//Etiqueta que permite saltar para esta parte da função através de goto rollback
rollback:
    // Liberta apenas os recursos que esta transação adquiriu.
    if (carteiraSellerAdquirida) {
        libertarRecurso(executorId, &seller->donoCarteira, &seller->lockCarteira, &seller->condDonoCarteira);
    }

    if (saldoSellerAdquirido) {
        libertarRecurso(executorId, &seller->donoSaldo, &seller->lockSaldo, &seller->condDonoSaldo);
    }

    if (carteiraBuyerAdquirida) {
        libertarRecurso(executorId, &buyer->donoCarteira, &buyer->lockCarteira, &buyer->condDonoCarteira);
    }

    if (saldoBuyerAdquirido) {
        libertarRecurso(executorId, &buyer->donoSaldo, &buyer->lockSaldo, &buyer->condDonoSaldo);
    }

    // Devolve o dinheiro reservado ao comprador.
    if (dinheiroReservado) {
        devolverReserva(buyer, valor);
        dinheiroReservado = 0;
    }

    // Só confirma o abort se a supervisora realmente o pediu.
    if (supervisorShouldAbort(executorId)) {
        supervisorAcknowledgeAbort(executorId);
        codigoRetorno = 2;
    }

    //Regista o rollback, ou seja, cria a mensagem que indica qual o trader que inicou a operação e qual a razão do rollback
    char msgRollback[256];
    snprintf(msgRollback, sizeof(msgRollback), "Rollback da transacao do trader %d: %s", executorId, motivoRollback != NULL ? motivoRollback : "motivo desconhecido");
    writeLog(msgRollback);
    return codigoRetorno;
}

//Função chamada pela supervisor quando escolhe um trader como vítima de um rollback
void clearingHouseAbortWakeup(int traderId) {
    //Como o ID do trader não é utilizado ele é ignorado. Isto evita um aviso de compilação de variável não utilizada
    (void)traderId;

    //Percorre todas as contas
    for (int i = 0; i < NUM_TRADERS; i++) {
        Conta *c = &mercado.contas[i];

        //Acorda as threads que estão à espera de adquirir a posse lógica do saldo
        pthread_mutex_lock(&c->lockSaldo);
        pthread_cond_broadcast(&c->condSaldo);
        pthread_cond_broadcast(&c->condDonoSaldo);
        pthread_mutex_unlock(&c->lockSaldo);

        //Acorda as threads que estão à espera de adquirir a posse lógica da carteira
        pthread_mutex_lock(&c->lockCarteira);
        pthread_cond_broadcast(&c->condDonoCarteira);
        pthread_mutex_unlock(&c->lockCarteira);
    }
}
