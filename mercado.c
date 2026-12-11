#include "mercado.h"
#include "logger.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>

//Declara a vriável global mercado do tipo Mercado
Mercado mercado;

void createMercado(void){
    //Inicializa o gerador de números aleatórios, isto faz com que os valores aleatórios sejam diferentes entre execuções do programa
    srand(time(NULL));
    //O ciclo percorre todas as contas existentes no mercado
    for(int i = 0; i < NUM_TRADERS; i++){
        /*Cria um ponteiro para a conta que está a ser inicializada
        mercado.contas[i] representa a conta com o índice i
        & permite obter o endereço dessa conta
        Conta *c declara um ponteiro para a estrutura do tipo Conta*/
        Conta *c = &mercado.contas[i];
        c->id = i;
        c->id_corretora = (rand() % NUM_CORRETORA);
        c->saldoLivre = 100000;
        c->saldoReservado = 0;
        for(int j = 0; j < NUM_ACOES; j++){
            c->carteira[j]= (rand() % 10) + 1;
        }
        pthread_mutex_init(&c->lockCarteira, NULL);
        pthread_mutex_init(&c->lockSaldo, NULL);
        pthread_cond_init(&c->condSaldo, NULL);
        /* Inicializa os recursos abortáveis como livres */
        c->donoSaldo = -1;
        c->donoCarteira = -1;
        /* Inicializa as condições de espera dos recursos */
        pthread_cond_init(&c->condDonoSaldo, NULL);
        pthread_cond_init(&c->condDonoCarteira, NULL);
    }
}

void destroyMercado(void){
    for(int i = 0; i < NUM_TRADERS; i++){
        Conta *c = &mercado.contas[i];
        pthread_mutex_destroy(&c->lockCarteira);
        pthread_mutex_destroy(&c->lockSaldo);
        pthread_cond_destroy(&c->condSaldo);
        //Destrui as condições dos recursos abortáveis 
        pthread_cond_destroy(&c->condDonoSaldo);
        pthread_cond_destroy(&c->condDonoCarteira);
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
            totalAcoes[j] += c->carteira[j];
        }
    }

    char msg[128];
    snprintf(msg, sizeof(msg), "Dinheiro total em circulacao: %ld.%02ld euros", dinheiroTotal/100, dinheiroTotal%100);
    writeLog(msg);

    for(int k = 0; k < NUM_ACOES; k++){
        snprintf(msg, sizeof(msg), "Numero de açoes de %d: %d", k, totalAcoes[k]);
        writeLog(msg);
    }
}
