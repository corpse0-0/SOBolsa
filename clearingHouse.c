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
    pthread_mutex_lock(lock);
    //verifica se o resurso tem um dono (!= -1) e se esse dono nao é a propria thread que pede para o adiquirir
    while(*donoRecurso != -1 && *donoRecurso != executorId){
        //apaga-se a espera antiga e pede-se uma nova pq o dono pode mudar durante a espera. E a matriz mostra sempre o verdadeiro dono
        supervisorClearWait(executorId);
        supervisorRegisterWait(executorId, *donoRecurso);

        //liberta o lock enquanto dorme para o dono conseguir libertar o recurso, e depois volta a tranca-lo ao acordar
        int espera = pthread_cond_timedwait(cond,lock,prazo);

        //a thread pode ter sido acordada pela supervisora por ter sido escolhida como vitima
        if(supervisorShouldAbort(executorId)){
            supervisorClearWait(executorId);
            pthread_mutex_unlock(lock);
            return RECURSO_ABORTADO;
        }

        if (espera != 0 && espera != ETIMEDOUT) {
            supervisorClearWait(executorId);
            pthread_mutex_unlock(lock);
            return RECURSO_ERRO;
        }

            // O prazo terminou e o recurso continua ocupado por outro trader.
        if (espera == ETIMEDOUT && *donoRecurso != -1 && *donoRecurso != executorId) {
            supervisorClearWait(executorId);
            pthread_mutex_unlock(lock);
            return RECURSO_TIMEOUT;
        }
    }

    // Mesmo que o recurso esteja livre, não o adquirimos se houver pedido de abort.
    if (supervisorShouldAbort(executorId)) {
        supervisorClearWait(executorId);
        pthread_mutex_unlock(lock);
        return RECURSO_ABORTADO;
    }

    *donoRecurso = executorId;
    //faz clear wait pq ja tem o recurso nao precisa mais de esperar.
    supervisorClearWait(executorId);
    pthread_mutex_unlock(lock);
    return RECURSO_OK;
}


static void libertarRecurso(int executorId, int *donoRecurso, pthread_mutex_t *lock, pthread_cond_t *cond) {
    pthread_mutex_lock(lock);

    if (*donoRecurso == executorId) {
        *donoRecurso = -1;
        pthread_cond_broadcast(cond);
    }

    pthread_mutex_unlock(lock);
}

//Esta função devolve ao comprador o dinheiro que tinha sido reservado
static void devolverReserva(Conta *buyer, long valor) {
    pthread_mutex_lock(&buyer->lockSaldo);
    
    buyer->saldoReservado -= valor;
    buyer->saldoLivre += valor;

    pthread_cond_broadcast(&buyer->condSaldo);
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

    
    //garante e reserva o dinheiro antes de tudo o resto, porque o dinheiro é o unico recurso pelo qual pode ter que esperar.
    Conta *buyer=&mercado.contas[buyerId];
    Conta *seller=&mercado.contas[sellerId]; 
    int dinheiroReservado = 0;

    // Flags que indicam quais recursos foram adquiridos.
    int saldoBuyerAdquirido = 0;
    int carteiraBuyerAdquirida = 0;
    int saldoSellerAdquirido = 0;
    int carteiraSellerAdquirida = 0;
    
    int codigoRetorno = 1;
    const char *motivoRollback = NULL;
    struct timespec prazo;

    if (clock_gettime(CLOCK_REALTIME, &prazo) != 0) {
        writeLog("Erro ao obter a hora para controlar o timeout.");
        return 1;
    }

    prazo.tv_sec += ESPERA_SALDO;
    pthread_mutex_lock(&buyer->lockSaldo);
    // while e não if: ao acordar, outra thread pode ter gasto o dinheiro antes de nós
    while(buyer->saldoLivre < valor){
        
        int resultado = pthread_cond_timedwait(
                &buyer->condSaldo,
                &buyer->lockSaldo,
                &prazo
            );

        
        //Verifica se a supervisor pediu que abortasse a transação
       if (supervisorShouldAbort(executorId)) {
            pthread_mutex_unlock(&buyer->lockSaldo);
            supervisorClearWait(executorId);
            supervisorAcknowledgeAbort(executorId);

            writeLog("Transacao abortada enquanto aguardava saldo.");
            return 2;
        }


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

    // Evita guardar saldo se existir pedido de abort pela supervisor
     // Verificar novamente antes de reservar.
    if (supervisorShouldAbort(executorId)) {
        pthread_mutex_unlock(&buyer->lockSaldo);
        supervisorClearWait(executorId);
        supervisorAcknowledgeAbort(executorId);

        writeLog("Transacao abortada antes da reserva do dinheiro.");
        return 2;
    }
    
    //guarda o saldo que é para nao estar incluido em outras trades
    buyer->saldoLivre-= valor;
    buyer->saldoReservado+= valor;
    dinheiroReservado = 1;

    pthread_mutex_unlock(&buyer->lockSaldo);
    // O prazo dos quatro recursos começa depois da reserva do dinheiro.
    if (clock_gettime(CLOCK_REALTIME, &prazo) != 0) {
        motivoRollback = "Erro ao obter a hora para controlar os recursos.";
        codigoRetorno = 1;
        goto rollback;
    }

    prazo.tv_sec += ESPERA_SALDO;

    int resultado = adquirirRecurso(executorId, &buyer->donoSaldo, &buyer->lockSaldo, &buyer->condDonoSaldo, &prazo);

     if (resultado != RECURSO_OK) {
            codigoRetorno = (resultado == RECURSO_ABORTADO || resultado == RECURSO_TIMEOUT) ? 2 : 1;
            motivoRollback = "Falha ao adquirir o saldo do comprador.";
            goto rollback;
     }
     saldoBuyerAdquirido = 1;

    resultado = adquirirRecurso(executorId, &buyer->donoCarteira, &buyer->lockCarteira, &buyer->condDonoCarteira, &prazo);

    if (resultado != RECURSO_OK) {
            codigoRetorno = (resultado == RECURSO_ABORTADO || resultado == RECURSO_TIMEOUT) ? 2 : 1;
            motivoRollback = "Falha ao adquirir a carteira do comprador.";
            goto rollback;
    }
    carteiraBuyerAdquirida = 1;
    resultado = adquirirRecurso(executorId, &seller->donoSaldo, &seller->lockSaldo, &seller->condDonoSaldo, &prazo);

     if (resultado != RECURSO_OK) {
            codigoRetorno = (resultado == RECURSO_ABORTADO || resultado == RECURSO_TIMEOUT) ? 2 : 1;
            motivoRollback = "Falha ao adquirir o saldo do vendedor.";
            goto rollback;
    }
    
    saldoSellerAdquirido = 1;

    resultado = adquirirRecurso(executorId, &seller->donoCarteira, &seller->lockCarteira, &seller->condDonoCarteira, &prazo);

    if (resultado != RECURSO_OK) {
        codigoRetorno = (resultado == RECURSO_ABORTADO || resultado == RECURSO_TIMEOUT) ? 2 : 1;
        motivoRollback = "Falha ao adquirir a carteira do vendedor.";
        goto rollback;
    }

    carteiraSellerAdquirida = 1;

    // Não começa a transferência se já existe pedido de abort.
    if (supervisorShouldAbort(executorId)) {
        codigoRetorno = 2;
        motivoRollback = "Transacao abortada antes da transferencia.";
        goto rollback;
    }
    // Verifica se o vendedor tem ações suficientes.
    pthread_mutex_lock(&seller->lockCarteira);

    if (seller->carteira[acaoId] < qnt) {
        pthread_mutex_unlock(&seller->lockCarteira);

        codigoRetorno = 1;
        motivoRollback = "Vendedor sem acoes suficientes.";
        goto rollback;
    }
    seller->carteira[acaoId] -= qnt;

    pthread_mutex_unlock(&seller->lockCarteira);

    // Transfere o dinheiro reservado para o vendedor.
    pthread_mutex_lock(&buyer->lockSaldo);
    buyer->saldoReservado -= valor;
    pthread_mutex_unlock(&buyer->lockSaldo);
    dinheiroReservado = 0;

    pthread_mutex_lock(&seller->lockSaldo);
    seller->saldoLivre += valor;
    pthread_cond_broadcast(&seller->condSaldo);
    pthread_mutex_unlock(&seller->lockSaldo);

    pthread_mutex_lock(&buyer->lockCarteira);
    buyer->carteira[acaoId] += qnt;
    pthread_mutex_unlock(&buyer->lockCarteira);


    // Entregar as ações ao comprador.
    libertarRecurso(executorId, &seller->donoCarteira, &seller->lockCarteira, &seller->condDonoCarteira);
    carteiraSellerAdquirida = 0;
 
    libertarRecurso( executorId, &seller->donoSaldo, &seller->lockSaldo, &seller->condDonoSaldo);
    saldoSellerAdquirido = 0;

    libertarRecurso(executorId, &buyer->donoCarteira, &buyer->lockCarteira, &buyer->condDonoCarteira);
    carteiraBuyerAdquirida = 0;

    libertarRecurso(executorId, &buyer->donoSaldo, &buyer->lockSaldo, &buyer->condDonoSaldo);
    saldoBuyerAdquirido = 0;

    if (supervisorShouldAbort(executorId)) {
        supervisorAcknowledgeAbort(executorId);
        writeLog("Pedido de abort recebido durante a transferencia; transacao concluida.");
    }
    char msg[160];
    snprintf(msg, sizeof(msg), "A conta %d comprou %d acoes de %d a conta %d por %ld.%02ld euros.", buyerId, qnt, acaoId, sellerId, valor / 100, valor % 100);
    writeLog(msg);
    return 0;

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

    char msgRollback[256];
    snprintf(msgRollback, sizeof(msgRollback), "Rollback da transacao do trader %d: %s", executorId, motivoRollback != NULL ? motivoRollback : "motivo desconhecido");
    writeLog(msgRollback);
    return codigoRetorno;
}


void clearingHouseAbortWakeup(int traderId) {
    (void)traderId;

    for (int i = 0; i < NUM_TRADERS; i++) {
        Conta *c = &mercado.contas[i];

        pthread_mutex_lock(&c->lockSaldo);
        pthread_cond_broadcast(&c->condSaldo);
        pthread_cond_broadcast(&c->condDonoSaldo);
        pthread_mutex_unlock(&c->lockSaldo);

        pthread_mutex_lock(&c->lockCarteira);
        pthread_cond_broadcast(&c->condDonoCarteira);
        pthread_mutex_unlock(&c->lockCarteira);
    }
}
