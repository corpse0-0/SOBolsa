#ifndef TRADER_H
#define TRADER_H

#include <pthread.h>
#include "types.h"

/*O que por num trader?*/
extern int comprarAcao(int numAcao,int qntAcao, double preco);

extern int venderAcao(int numAcao,int qntAcao, double preco);

#endif