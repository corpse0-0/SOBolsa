#ifndef TYPES_H
#define TYPES_H

/*Tipos de coisas que deverao ser partilhadas por todos neste programa.*/

#include <pthread.h>

#ifndef NUM_TRADERS
#define NUM_TRADERS 10 //numero de traders
#endif

#ifndef NUM_ACOES
#define NUM_ACOES 4 //nuemero de acoes no mercado
#endif

#ifndef NUM_CORRETORA
#define NUM_CORRETORA 3 //numero de corretoras no mercado
#endif

//dinheiro guardado em centimos inteiros. Para nao desaparecer cash

typedef struct {
    int id; //id da conta
    int id_corretora;
    long saldoLivre; //saldo da conta que pode ser usado
    long saldoReservado; //saldo da conta que esta reservado
    int carteira[NUM_ACOES]; //acoes da conta livres
    pthread_mutex_t lockSaldo;//mutex que atua sobre o saldo em geral
    pthread_mutex_t lockCarteira;//mutex para a carteira em geral
    pthread_cond_t condSaldo; //cond para o saldo
    int donoSaldo; //ID do trader que retém o Saldo
    int donoCarteira; // ID  do trader que retém a Carteira
    pthread_cond_t condDonoSaldo; //Condição de espera de libertação do Saldo
    pthread_cond_t condDonoCarteira; //Condição de eespera de libertação da Carteira
} Conta;

/*O mercado so tem as contas que estao no mercado e os stocks que estao no mercado*/
typedef struct {
    Conta contas[NUM_TRADERS];
} Mercado;

#endif
