#include "trader.h"
#include "types.h"
#include "clearingHouse.h"
#include "logger.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>

void *trade(void *arg){
    //Identifica qual o trader que está a ser tratado
    int id = *(int *)arg;
    //Inicializa Contadores
    int falhas = 0; //Regista quaantas operações falharam para este trader
    int sucessos = 0; //Regista quantas operações foram concluídas com sucesso
    //Inicializa variáveis
    int comprador; //Guarda o ID da conta que compra as ações
    int vendedor; //Guarda o ID da conta que vende as ações

    //Gera um semente aleatória
    unsigned int seed = (unsigned int)time(NULL) + (unsigned int)id;//para ser diferente em todas as threads
    /*Determina quantas operações o trader vai tentar realizar
    rand_r(&seed) gera um núemro pseudoaleatório utilizando a semente seed*/
    int num_operacoes = MIN_OPERACOES + rand_r(&seed) % (MAX_OPERACOES - MIN_OPERACOES +1);

    //O ciclo executa as operações do trader
    for(int i = 0; i < num_operacoes; i++){
        //0 compra, 1 venda
        int cOUv = rand_r(&seed) % 2;
        
        //Escolhe outro trader
        int segundoId = rand_r(&seed) % (NUM_TRADERS);
        //Evita escolher o prórpio trader 
        if(segundoId == id){
            if(segundoId == 0){
                segundoId+=1;
            }else{
            segundoId-=1;
            }
        }

        //Escolhe aleatoriamente qual a ação que vais er transacionada
        int acaoCV= rand_r(&seed) % (NUM_ACOES);

        //Escolhe a quantidade de ações que o trader pretende transacionar
        int qnt= 1 + rand_r(&seed) % 2;

        //Escolhe o preco por ação entre 10 e 5 euros
        long ppa = 500 + rand_r(&seed) % (1000 - 500 +1);

        //Ponteiro para uma cadeia de caracteres que indica o tipo de operação
        const char *tipoOpp;

        //Se o trader decidir comprar
        if(cOUv == 0){
            comprador =id;
            vendedor = segundoId;
            tipoOpp = "compra";
        }else{ //Se o trader decidir vender
            comprador =segundoId;
            vendedor = id;
            tipoOpp = "venda";
        }

        //Executa a transferência chamando a função completeTransfer(). É aqui que ocorre a ligação entre trader e a ClearingHouse
        if(completeTransfer(id, comprador, vendedor,acaoCV,qnt,ppa*qnt) == 0){
                //O contador aumenta
                sucessos+=1;
                //char msg[128];
                //snprintf(msg, sizeof(msg), "Foi realizada uma %s pela conta %d, de %d shares da acao %d, por %ld.%02ld euros cada", tipoOpp, id, qnt, acaoCV, ppa/100, ppa%100);
                //writeLog(msg);
            }else{ //Se ocorrer uma falha
                //O contador aumenta
                falhas+=1;
                //Cria o array de caracters com espaço para guardar a mensagem
                char msg[128];
                //Contrói a mensagem
                snprintf(msg, sizeof(msg), "%d: Falha ao realizar a %s", id, tipoOpp);
                //Escreve a mensagem no logger
                writeLog(msg);
        }
    }
    //Cria o array de caracters com espaço para guardar a mensagem
    char msg[128];
    //Contrói a última mensagem com o resumo das operações do trader
    snprintf(msg, sizeof(msg), "Ocurreram um total de %d falhas e um total de %d sucessos para o trader %d", falhas, sucessos, id);
    //Escreve a mensagem no logger
    writeLog(msg);
    //Termina a thread
    return NULL;
}

