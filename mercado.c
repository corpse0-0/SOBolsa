#include "mercado.h"
#include "logger.h"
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
        c->saldoLivre = 100000;
        c->saldoReservado = 000;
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


//depois mudar isto para dar return nos totais para comparar com os valores iniciais e ser capaz de dizer se desapareceu alguma coisa quando estivermos a testar
void calculadoraMercado(void){
    long dinheiroTotal = 0;
    int totalAcoes[NUM_ACOES] = {0};
    //passa pelas contas uma a uma e soma o saldo
    for(int i =0; i <NUM_TRADERS; i++){
        Conta *c = &mercado.contas[i];
        dinheiroTotal += c->saldoLivre+c->saldoReservado;
        //passa pelas acoes da conta uma a uma e soma a quantidade de acoes j ao seu numero no total acoes
        for(int j = 0; j < NUM_ACOES; j++){
            totalAcoes[j] += c->carteira[j]+c->carteiraReservada[j];
        }
    }

    double dtFormatado = dinheiroTotal/100 + dinheiroTotal%100;
    char msg[128];
    snprintf(msg, sizeof(msg), "Dinheiro total em circulacao: %.02f euros", dtFormatado);
    writeLog(msg);

    for(int k = 0; k < NUM_ACOES; k++){
        snprintf(msg, sizeof(msg), "Numero de açoes de %d: %d", k, totalAcoes[k]);
        writeLog(msg);
    }
}