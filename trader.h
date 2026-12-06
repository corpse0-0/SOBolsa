#ifndef TRADER_H
#define TRADER_H

#include <pthread.h>
#include "types.h"

/*O que por num trader?*/

/*0 para sucesso, 1 para falha*/
extern int comprarAcao(int numAcao,int qntAcao, double preco,int traderId);

/*0 para sucesso, 1 para falha*/
extern int venderAcao(int numAcao,int qntAcao, double preco, int traderId);

#endif