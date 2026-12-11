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
        //Atribui à conta o seu identificador
        c->id = i;
        //Atribui aleatoriamente uma corretora à conta
        c->id_corretora = (rand() % NUM_CORRETORA);
        //Inicializa os dois tipos de saldos
        c->saldoLivre = 100000; //dinheiro que pode ser utilizado nas transações
        c->saldoReservado = 0; //representa dinheiro que já foi separado para uma transação, mas que ainda não foi tranferido

        //O ciclo percorre todas as ações existentesna carteira da conta
        for(int j = 0; j < NUM_ACOES; j++){
            //Atribui uma quantidade aleatória entre 1 e 10 a cada tipo de ação, o que permite que os traders tenham carteiras diferentes
            c->carteira[j]= (rand() % 10) + 1;
        }

        //Inicializa dois mutex
        pthread_mutex_init(&c->lockCarteira, NULL); //protege a carteira de ações
        pthread_mutex_init(&c->lockSaldo, NULL); //protege o acesso aos dados relacionados com o saldo
        pthread_cond_init(&c->condSaldo, NULL);
        
        //Inicializa os recursos abortáveis como estando livres
        c->donoSaldo = -1;
        c->donoCarteira = -1;
        
        //Inicializa as condições de espera dos recursos
        pthread_cond_init(&c->condDonoSaldo, NULL);
        pthread_cond_init(&c->condDonoCarteira, NULL);
    }
}

void destroyMercado(void){
    for(int i = 0; i < NUM_TRADERS; i++){
        Conta *c = &mercado.contas[i];
        
        //Destrói os dois mutexes da conta
        pthread_mutex_destroy(&c->lockCarteira);
        pthread_mutex_destroy(&c->lockSaldo);
        
        //Destrui as variáveis de condição
        pthread_cond_destroy(&c->condSaldo);
        pthread_cond_destroy(&c->condDonoSaldo);
        pthread_cond_destroy(&c->condDonoCarteira);
    }
}


//depois mudar isto para dar return nos totais para comparar com os valores iniciais e ser capaz de dizer se desapareceu alguma coisa quando estivermos a testar
void calculadoraMercado(void){
    //Cria a variável que vai guardar a quantidade total de dinheiro existente em todas as contas
    long dinheiroTotal = 0;
    //Cria um vetor que vai guardar o total de cada tipo de ação existente no mercado
    int totalAcoes[NUM_ACOES] = {0};
    //Passa pelas contas uma a uma e soma o saldo
    for(int i =0; i <NUM_TRADERS; i++){
        Conta *c = &mercado.contas[i];
        dinheiroTotal += c->saldoLivre+c->saldoReservado;
        //Passa pelas acoes da conta uma a uma e soma a quantidade de acoes j ao seu numero no total acoes
        for(int j = 0; j < NUM_ACOES; j++){
            totalAcoes[j] += c->carteira[j];
        }
    }

    //Cria uma cadeia de characters com espaço para guardar a mensagem que será escrita no log
    char msg[128];
    /*sizeof(msg) tamanho máximo do espaço disponível
    O texto em "" é o formato que a mensagem terá
    dinheiroTotal/100 transforma os cêntimos em euros inteiros
    dinheiroTotal%100 obtem os centimos restantes
    */
    snprintf(msg, sizeof(msg), "Dinheiro total em circulacao: %ld.%02ld euros", dinheiroTotal/100, dinheiroTotal%100);
    //Envia a mensagem para o logger, onde será escrita no ficheiro.
    writeLog(msg);

    //Percorre todas as ações e cria uma mensagem para cada uma que depois envia para o logger
    for(int k = 0; k < NUM_ACOES; k++){
        snprintf(msg, sizeof(msg), "Numero de açoes de %d: %d", k, totalAcoes[k]);
        writeLog(msg);
    }
}
