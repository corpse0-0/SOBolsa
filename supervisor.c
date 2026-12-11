#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>

#include "supervisor.h"
#include "types.h"
#include "logger.h"

#define INTERVALO_SUPERVISAO 1
/*Intervalo de tempo entre as supervisões em segundos*/

/*
Esta é a matriz de adjacências, utilizada para representar as dependências entre traders 
dependencias[0][1] = 1
O trader 0 está à espera de um recurso do trader 1, ou seja trader 0 depende do trader 1.
dependencias[0][1] = 0
O trader 0 não depende do trader 1. Não está à espera de um recurso de 1.
*/
static int dependencias[NUM_TRADERS][NUM_TRADERS];

/* Como várias threads podem aceder à matriz de depnendências, é necessário proteger os seus dados para que não lhe possam aceder vários traders ao mesmo tempo*/
static pthread_mutex_t mutexSupervisor;

/* Variável que permite acordar a supervisora ou terminá-la.*/
static pthread_cond_t condSupervisor;

/* Indica se a supervisora deve terminar. 0 não termina 1 deve terminar */
static int terminarSupervisor = 0;

/* Vetor que indica se cada trader recebeu ou não um pedido de abort, 0 não recebeu, 1 recebeu*/
static int abortRequested[NUM_TRADERS];

/* Vetor que guarda o número de vezes que cada trader foi pedido para abortar o que permite com que não seja sempre o mesmo trader a ser escolhido.*/
static int numeroAborts[NUM_TRADERS];

/* Callback para acordar um trader que esteja à espera */
static void (*abortCallback)(int) = NULL;

/*Função que prepara a supervisor antes de ela começar a trabalhar*/
void supervisorInit(void) {

    pthread_mutex_init(&mutexSupervisor, NULL);
/*Cria e inicializa o mutex que irá proteger as estruturas da supervisor*/
    pthread_cond_init(&condSupervisor, NULL);
/*Inicializa a variável que permite acordar a supervisor*/

/*Variáveis de controlo*/
    terminarSupervisor = 0;
    abortCallback = NULL;

/* Inicializa a matriz com todas as dependências a zero. */
    for (int i = 0; i < NUM_TRADERS; i++) {
/*Inicializar os vetores*/
        abortRequested[i] = 0;
        numeroAborts[i] = 0;

        for (int j = 0; j < NUM_TRADERS; j++) {
            dependencias[i][j] = 0;
        }
    }
}


void supervisorRegisterWait(int waiter, int owner) {

/* Impede que sejam utilizados IDs inválidos, e que um trader esteja à espera de si mesmo */
    if (waiter < 0 || waiter >= NUM_TRADERS ||
        owner < 0 || owner >= NUM_TRADERS ||
        waiter == owner) {
        return;
    }
/*Bloqueia o mutex impedindo assim que outra thread altere a matriz enquanto estamos a modificá-la*/
    pthread_mutex_lock(&mutexSupervisor);

/* Marca as dependências na matriz */
    dependencias[waiter][owner] = 1;

/*Liberta o mutex de modo a que os outros traders lhe possam aceder*/
    pthread_mutex_unlock(&mutexSupervisor);
}


void supervisorClearWait(int waiter) {

/*Confirma que o Id do waiter é válido*/
    if (waiter < 0 || waiter >= NUM_TRADERS) {
        return;
    }

/*Bloqueia o mutex, impedindo os outros traders de lhe aceder*/
    pthread_mutex_lock(&mutexSupervisor);

/*Percorre a linha do trader recebido e coloca todas as dependências de saída desse trader a zero */
    for (int i = 0; i < NUM_TRADERS; i++) {
        dependencias[waiter][i] = 0;
    }
/*Liberta o mutex */
    pthread_mutex_unlock(&mutexSupervisor);
}


int supervisorShouldAbort(int traderId) {

/* Valida o ID do trader recebido */
    if (traderId < 0 || traderId >= NUM_TRADERS) {
        return 0;
    }

/* Protege o acesso ao vetor abortRequest enaqunto a supervisor o está a alterar*/
    pthread_mutex_lock(&mutexSupervisor);

/* Guarda na variável resultado o estado do pedido de abort daquele trader */
    int resultado = abortRequested[traderId];

/* Liberta o mutex */
    pthread_mutex_unlock(&mutexSupervisor);

/*Devolve o resultado, se delver 0 p trader não recebeu nenhum pedido de abort, se devolver 1 o trader recebeu um pedido abort */
    return resultado;
}

/*Deve ser chamada depois de o trader tratar do abort e realizar o rollback */
void supervisorAcknowledgeAbort(int traderId) {

/* Validar o ID do trader recebido */
    if (traderId < 0 || traderId >= NUM_TRADERS) {
        return;
    }

/*Bloquear o mutex */
    pthread_mutex_lock(&mutexSupervisor);

/*Indica se o trader já tratou do pedido*/
    abortRequested[traderId] = 0;

/* Remove dependências que estavam registadas para esse trader */
    for (int i = 0; i < NUM_TRADERS; i++) {
        dependencias[traderId][i] = 0;
    }
/*Liberta o mutex*/
    pthread_mutex_unlock(&mutexSupervisor);
}


void supervisorSetAbortCallback(void (*callback)(int)) {

/*Bloquear o mutex*/
    pthread_mutex_lock(&mutexSupervisor);

/*Guarda o endereço da função de saída*/
    abortCallback = callback;

/*Liberta o mutex*/
    pthread_mutex_unlock(&mutexSupervisor);
}


typedef struct {
/*estado = 0 significa  que o trader ainda não foi visitado
estado = 1 significa que o trader está a ser visitado
estado = 2 significa que o trader já foi completamente visitado */
    int estado[NUM_TRADERS];

/* Guarda os traders que estão a ser visitados naquele percurso*/
    int pilha[NUM_TRADERS];

/*Indica quantos traders estão atualmente na pilha*/
    int profundidade;

/*Guarda todos os traders que formam o ciclo encontrado*/
    int ciclo[NUM_TRADERS];

/*Número de traders que fazem parte do ciclo encontrado*/
    int tamanhoCiclo;

/*Indica se já foi encontrado um ciclo */
    int encontrado;

} DFSInfo;

/*A função recebe o ID do trader que estamos a analisar e a estrutura onde guardamos a informação da pesquisa */
static void dfs(int atual, DFSInfo *info) {

/*Verifica se um ciclo já foi encontrado*/
    if (info->encontrado) {
        return;
    }

/*Marca o trader como estando a ser visitado neste momento*/
    info->estado[atual] = 1;

/*Guarda o trader na pilha e aumenta a profundidade*/
    info->pilha[info->profundidade++] = atual;

/*Percorre todos os traders até encontrar uma dependência, se esta não existir passa para o próximo trader*/
    for (int i = 0; i < NUM_TRADERS; i++) {

        if (dependencias[atual][i] == 0) {
            continue;
        }

/*Verifica se o trader já foi visitado*/
        if (info->estado[i] == 0) {
/*Se não foi visitado voltamos a chamara a função dfs*/
            dfs(i, info);

/**/
            if (info->encontrado) {
                return;
            }
        }

/*Se o trader já foi visitado significa que existe um ciclo (A->B->A)*/
        else if (info->estado[i] == 1) {

            int inicio = 0;

/* Procurar o trader onde começa o ciclo na pilha */
            while (inicio < info->profundidade && info->pilha[inicio] != i) {
                inicio++;
            }

/* Copia os traders que fazem parte do ciclo para o vetor ciclo */
            info->tamanhoCiclo = 0;

            for (int j = inicio; j < info->profundidade; j++) {

                info->ciclo[info->tamanhoCiclo++] =
                    info->pilha[j];
            }

/*Indica que foi encontrado um ciclo e a pesquisa termina*/
            info->encontrado = 1;
            return;
        }
    }

/*Se não for encontrado nenhum ciclo a partir daquele trader, ele é retirado da pliha e marcado como completamente visitado */
    info->profundidade--;
    info->estado[atual] = 2;
}

static int encontrarDeadlock(DFSInfo *info) {

/* Inicializa a informação da necessária para a pesquisa */
    for (int i = 0; i < NUM_TRADERS; i++) {
        info->estado[i] = 0;
    }

/*Preparar a pilha e os resultados da pesquisa*/
    info->profundidade = 0;
    info->tamanhoCiclo = 0;
    info->encontrado = 0;

/*Começa a pesquisa a partir apenas de cada trader que ainda não esteja marcado como visistado*/
    for (int i = 0; i < NUM_TRADERS; i++) {

/*Se o trader em estudo não foi visitado chama a função dfs para começar a pesquisa DFS a partir dele*/
        if (info->estado[i] == 0) {

            dfs(i, info);

/*Verifica-se se foi encontrado um ciclo. Se o encontrar devolve 1 se não encontrar nenhum devolve 0*/
            if (info->encontrado) {
                return 1;
            }
        }
    }

    return 0;
}


static int escolherVitima(DFSInfo *info) {

/*Inicializar as variáveis*/
    int vitima = -1;
    int menorNumeroAborts = 0;

/*Percorre todos od traders do ciclo*/
    for (int i = 0; i < info->tamanhoCiclo; i++) {

        int trader = info->ciclo[i];

/*Se um trader já recebeu um pedido de abort este não é escolhido */
        if (abortRequested[trader]) {
            continue;
        }

/*Compara o número de aborts para poder escolher o trader com menos aborts anteriores*/
        if (vitima == -1 || numeroAborts[trader] < menorNumeroAborts) {
            vitima = trader;
            menorNumeroAborts = numeroAborts[trader];
        }
    }
/*Depois de escolhida a vitima devolve-a, se não existir nenhum trader que possa ser escolhido a função devolve -1*/
    return vitima;
}

/*Foi utilizado este formato pois será utilizada com pthread_create()
Foi utilizada IA para criar e perceber o porque desta assinatura inicial*/
void *supervisor(void *arg) {

/*Este formato obriga a que seja recebido um arg mas como não o usamos ignoramo-lo*/
/*Isto permite evitar erros do compilador de argumento não utilizado*/
    (void)arg;

/*Utilizado para escrever as mensagens que serão posteriormente escritas no logger*/
    char mensagem[256];

/*A supervisor entra num ciclo infinito, onde só termina quando recebe uma ordem de paragem utilizando a variável terminarSupervisor*/
    while (1) {

/*Bloqueia o mutex garantindo que n inguém altera as estruturas protegidas enquando a supervisor está a trabalhar com elas*/
        pthread_mutex_lock(&mutexSupervisor);

/*Define um tempo de espera/prazo em que a supervisor está adormecida
Aqui foi recorrido o uso de AI*/
        struct timespec prazo;

        clock_gettime(CLOCK_REALTIME, &prazo); /*Obtem a hora atual*/

        prazo.tv_sec += INTERVALO_SUPERVISAO; /*Adiciona-lhe um segundo*/

/*Esta instrução faz com que a supervisor espere até:
A supervisor for acordada por outra thread utilizando pthread_cond_signal
O prazo termina e a supervisora acorda automaticamente*/
        pthread_cond_timedwait(
            &condSupervisor,
            &mutexSupervisor,
            &prazo
        );

/* Verifica se foi pedida a terminação da supervisor */
        if (terminarSupervisor) {
/*Se for pedido a terminação o mutex é libertado e sai do ciclo*/
            pthread_mutex_unlock(&mutexSupervisor);
            break;
        }

/*Cria uma estrutura para guardar todos os dados da pesquisa de deadlocks*/
        //DFSInfo info;
/*Chama a função encontrarDeadlock que percorre o grafo e procura ciclos
Recebe 1 se foi encontrado um ciclo e 0 se não foi encontrado*/
        //int existeDeadlock = encontrarDeadlock(&info);

/*Se existir um deadlock chama a função escolherVitima para que ela possa escolher o trader que deverá abortar*/
        //int vitima = -1;


/* Verifica se já existe algum pedido de abort pendente. */
int abortPendente = 0;

for (int i = 0; i < NUM_TRADERS; i++) {
    if (abortRequested[i]) {
        abortPendente = 1;
        break;
    }
}

/* Inicializa as estruturas da pesquisa. */
/*Cria uma estrutura para guardar todos os dados da pesquisa de deadlocks*/
DFSInfo info;
int existeDeadlock = 0;

/*Se existir um deadlock chama a função escolherVitima para que ela possa escolher o trader que deverá abortar*/
int vitima = -1;

/*Só procura novos deadlocks e escolhe uma vítima quando não existe nenhum pedido de abort pendente.*/
if (!abortPendente) {
    existeDeadlock = encontrarDeadlock(&info);

    if (existeDeadlock) {
        vitima = escolherVitima(&info);

        if (vitima != -1) {
            /* Marca o pedido de abort. */
            abortRequested[vitima] = 1;
            /* Atualiza o número de aborts dessa vítima. */
            numeroAborts[vitima]++;
        }
    }
}

/*Guarda o callback que está registado, o que faz com que possa ser obtido o ponteiro de forma protegida antes de libertar o mutex*/
        void (*callback)(int) = abortCallback;
/*Liberta o mutex pois a supervisor terminou a análise protegida pelo mutex*/
        pthread_mutex_unlock(&mutexSupervisor);

/*SE encontrou um deadlock e escolheu uma vitima, constroí uma mensagem e escreve-a no ficheiro de log*/
        if (existeDeadlock && vitima != -1) {

            snprintf(
                mensagem,
                sizeof(mensagem),
                "DEADLOCK DETETADO! Ciclo com %d traders. "
                "Trader %d escolhido para rollback.",
                info.tamanhoCiclo,
                vitima
            );

            writeLog(mensagem);

/*SE existir um callback registado chama-o, assim acorda o trader vitima, caso este esteja bloqueado numa variável de condição*/
            if (callback != NULL) {
                callback(vitima);
            }
        }
    }
/*Quando sair do ciclo escreve a mensagem no log em que a supervisor terminou e termina a thread*/
    writeLog("Thread supervisora terminada.");

    return NULL;
}


void supervisorStop(void) {

/*Bloqueia o mutex*/
    pthread_mutex_lock(&mutexSupervisor);
/*Altera a variável terminarSupervisor para 1*/
    terminarSupervisor = 1;

/*Chama a pthread_cond_signal() para acordar a supervisor imediatamente, caso esta esteja em espera*/
    pthread_cond_signal(&condSupervisor);
/*Liberta o mutex*/
    pthread_mutex_unlock(&mutexSupervisor);
}


void supervisorDestroy(void) {
/*Destrói o mutex mutexSupervisor*/
    pthread_mutex_destroy(&mutexSupervisor);
/*Destrói a variável de condição condSupervisor*/
    pthread_cond_destroy(&condSupervisor);
}
