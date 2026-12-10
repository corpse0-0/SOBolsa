#ifndef TYPES_H
#define TYPES_H

/*Tipos de coisas que deverao ser partilhadas por todos neste programa.*/

#include <pthread.h>

typedef enum { COMPRA, VENDA } TipoDeOrdem; //Idicara se a ordem é uma compra ou uma venda
typedef enum { PENDENTE, EXECUTADA, REJEITADA, ABORTADA } EstadoDaOrdem; //Indicara o estado em que uma ordem se encontra

#define NUM_TRADERS 10 //numero de traders
#define NUM_ACOES 4 //nuemero de acoes no mercado
#define MAX_ORDEMS 20 //numero maximo de ordens, para fazer os arrays do orderbook
#define NUM_CORRETORA 3 //numero de corretoras no mercado

//dinheiro guardado em centimos inteiros. Para nao desaparecer cash

typedef struct {
    int id; //id da ordem em si
    int traderId; //id do trader que vende ou compra acao
    TipoDeOrdem tipo; // tipo de ordem, compra ou venda
    int acaoId; //id da acao involvida na ordem
    int quantidade; //quantidade a ser vendida ou comprada
    long preco; //preço de oferta ou preço minimo aceite
    EstadoDaOrdem estado; //estado de completion da ordem
} Ordem;

typedef struct {
    int id; //id da conta
    int id_corretora;
    long saldoLivre; //saldo da conta que pode ser usado
    long saldoReservado; //saldo da conta que esta reservado por uma ordem
    int carteira[NUM_ACOES]; //acoes da conta livres
    int carteiraReservada[NUM_ACOES]; //acoes da conta reservadas por uma ordem
    pthread_mutex_t lockSaldo;//mutex que atua sobre o saldo em geral
    pthread_mutex_t lockCarteira;//mutex para a carteira em geral
    pthread_cond_t condSaldo; //cond para o saldo
    int donoSaldo; //ID do trader que retém o Saldo
    int donoCarteira; // ID  do trader que retém a Carteira
    pthread_cond_t condDonoSaldo; //Condição de espera de libertação do Saldo
    pthread_cond_t condDonoCarteira; //Condição de eespera de libertação da Carteira
} Conta;

typedef struct{
    Ordem ordems[MAX_ORDEMS]; //ordens pendentes, compras ou vendas
    int n; //quantidade de ordens no RegistoDeOrdems
} RegistoDeOrdems;

typedef struct {
    int id;
    RegistoDeOrdems compras;
    RegistoDeOrdems vendas;
    pthread_mutex_t lock;  
} Acao;


/*O mercado so tem as contas que estao no mercado e os stocks que estao no mercado*/
typedef struct {
    Conta contas[NUM_TRADERS];
    Acao acao[NUM_ACOES];
} Mercado;

#endif
