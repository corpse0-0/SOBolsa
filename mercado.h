#ifndef MERCADO_H
#define MERCADO_H
#include "types.h"

extern Mercado mercado;

/*Inicializa o mercado, contas, acoes, mutexes etc antes de criar threads.*/
void createMercado(void);

/*Destroi os mutexes. !!Chamar depois dos joins*/
void destroyMercado(void);

/*Calcula os totais de dinheiro e acaoes em circulaçao
Escreve no logger.
Prova que o programa esta a funcionar direito e que nao desaparece nada.
!!Não chamar quando ainda há threads a correr pq pode haver duplicaçoes ou desaparecimento de recursos.*/
void calculadoraMercado(void);

#endif
