/*Trabalho realizado por
Beatriz Lopes 132384
Matilode Moreira 132357 */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "types.h"
#include "logger.h"
#include "mercado.h"
#include "trader.h"
#include "clearingHouse.h"

int main(void){

    createMercado();

    createLogger("testelog.txt");

    calculadoraMercado();

    pthread_t threads[NUM_TRADERS];
    int ids[NUM_TRADERS];

    for(int i=0; i < NUM_TRADERS; i++){
        ids[i]=i;
        pthread_create(&threads[i], NULL, trade, &ids[i]);
    }
    for(int i=0; i < NUM_TRADERS; i++){
        pthread_join(threads[i], NULL);
    } 

    calculadoraMercado();
    closeLogger();
    destroyMercado();
    return 0;
}

/*
Talvez podemos fazer com que cada Trader tenha as suas informações, tipo quando dinheiro tem, quais os seus títulos o que é que ele quer num ficheiro dividido por tabs
, tal como fizemos para o primeiro trabalho no ficheiro da base de dados.
Assim cada uma das threads ou seja cada uma das threads lê o seu ficheiro, (a primeira recebe o primeiro ficheiro, etc...) e coloca os dados para os arrays respetivos,
tipo um array associativo de títulos e os seus valores, e uma variável mutex para o dinheiro que eles tem.

Cada cliente deve conseguir analisar o mercado (o que é o mercado? como é que o simulamos?), submeter as suas ordens(pedidos de trocas, que têm de ser aceites ou não), e
atualizar a sua carteira.
*/

/*
Fazemos a main a thread supervisora ou o mercado?
A thread supervisora deve analisar pericodicamente o estado das transações pendentes, mapeiando as dependências de bloqueio(ainda não percebi o que é isto) entre threads
e detetar cenários de deadlock(duas ou mais threads ficam bloquadas indefinidamente, à espera de recursos que estão a ser utilizados umas pelas outras) causadas por ordens
cruzadas em espera circular.
*/

/*Por outro lado como caralhos é que fazemos o mercado? UM monte de arrays com toda a informação, isso parece demasiado complicado e longo, deve haver alguma maneira mais 
simples de fazer isto mas agora não me está a vir á cabeça.*/
