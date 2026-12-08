#include "clearingHouse.h"
#include "types.h"
#include "mercado.h"
#include "logger.h"
#include <pthread.h>

int min_id(int a, int b) {
    return (a < b) ? a : b;
}


int completeTransfer(int buyerId, int sellerId, int acaoId, int qnt, long valor){
    if(buyerId == sellerId){
        writeLog("A trade deve ser feita entre contas diferentes.");
        return 1;
    }
    Conta *buyer=&mercado.contas[buyerId];
    Conta *seller=&mercado.contas[sellerId];    
    pthread_mutex_lock(&buyer->lockSaldo);
    while(buyer->saldoLivre < valor){
        pthread_cond_wait(&buyer->condSaldo, &buyer->lockSaldo);
    }
    buyer->saldoLivre-= valor;
    buyer->saldoReservado+= valor;

    pthread_mutex_unlock(&buyer->lockSaldo);
    return 0;
}
