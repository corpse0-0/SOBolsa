#include "mercado.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>


Mercado mercado;

void createMercado(void){
    srand(time(NULL));
    for(int i = 0; i < NUM_TRADERS; i++){
        Conta *c = &mercado.contas[i];
        c->id = i;
        c->id_corretora = (rand() % NUM_CORRETORA);
        c->saldoLivre = 1000.00;
        c->saldoReservado = 0.00;
        for(int j = 0; j < NUM_ACOES; j++){
            c->carteira[j]= (rand() % 10) + 1;
            c->carteiraReservada[j] = 0;
        }
        pthread_mutex_init(&c->lockCarteira, NULL);
        pthread_mutex_init(&c->lockSaldo, NULL);
    }

    for(int i = 0; i < NUM_ACOES; i++){
        Acao *a = &mercado.acao[i];
        a->id = i;
        a->compras.n=0;
        a->vendas.n=0;
        pthread_mutex_init(&a->lock, NULL);
    }
}

void destroyMercado(void){
    for(int i = 0; i < NUM_TRADERS; i++){
        Conta *c = &mercado.contas[i];
        pthread_mutex_destroy(&c->lockCarteira);
        pthread_mutex_destroy(&c->lockSaldo);
    }
    for(int i = 0; i < NUM_ACOES; i++){
        Acao *a = &mercado.acao[i];
        pthread_mutex_destroy(&a->lock);
    }
}