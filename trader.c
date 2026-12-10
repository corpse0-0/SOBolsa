#include "trader.h"
#include "types.h"
#include "clearingHouse.h"
#include "logger.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>

void *trade(void *arg){
    int id = *(int *)arg;
    int falhas = 0;
    int sucessos = 0;
    int comprador;
    int vendedor;

    unsigned int seed = (unsigned int)time(NULL) + (unsigned int)id;//para ser diferente em todas as threads
    int num_operacoes = MIN_OPERACOES + rand_r(&seed) % (MAX_OPERACOES - MIN_OPERACOES +1);

    for(int i = 0; i < num_operacoes; i++){
        //0 compra, 1 venda
        int cOUv = rand_r(&seed) % 2;
        
        //outro trader
        int segundoId = rand_r(&seed) % (NUM_TRADERS);
        if(segundoId == id){
            if(segundoId == 0){
                segundoId+=1;
            }else{
            segundoId-=1;
            }
        }

        int acaoCV= rand_r(&seed) % (NUM_ACOES);

        int qnt= 1 + rand_r(&seed) % 2;

        //preco por acao entre 10 e 5 euros
        long ppa = 500 + rand_r(&seed) % (1000 - 500 +1);

        const char *tipoOpp;

        if(cOUv == 0){
            //compra
            comprador =id;
            vendedor = segundoId;
            tipoOpp = "compra";
        }else{
            //venda
            comprador =segundoId;
            vendedor = id;
            tipoOpp = "venda";
        }

        if(completeTransfer(id, comprador, vendedor,acaoCV,qnt,ppa*qnt) == 0){
                sucessos+=1;
                //char msg[128];
                //snprintf(msg, sizeof(msg), "Foi realizada uma %s pela conta %d, de %d shares da acao %d, por %ld.%02ld euros cada", tipoOpp, id, qnt, acaoCV, ppa/100, ppa%100);
                //writeLog(msg);
            }else{
                falhas+=1;
                char msg[128];
                snprintf(msg, sizeof(msg), "%d: Falha ao realizar a %s", id, tipoOpp);
                writeLog(msg);
        }
    }
    char msg[128];
    snprintf(msg, sizeof(msg), "Ocurreram um total de %d falhas e um total de %d sucessos para o trader %d", falhas, sucessos, id);
    writeLog(msg);
    return NULL;
}

