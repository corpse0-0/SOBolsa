#ifndef TRADER_H
#define TRADER_H

#define MIN_OPERACOES 5
#define MAX_OPERACOES 10

/*0 para sucesso, 1 para falha
manter se fizermos livro de ordens*/
//extern int comprarAcao(int numAcao,int qntAcao, double preco,int traderId);

/*0 para sucesso, 1 para falha
manter se fizermos livro de ordems*/
//extern int venderAcao(int numAcao,int qntAcao, double preco, int traderId);

/*recebe o endereço do id da trader,escolhe aleatoriamente se vai comprar ou vender, escolhe outro trader aleatorio, escolhe a acao e quantidade e chama completeTransfer e escreve o resultado no logger
Repete-se n vezes e escreve um resumo de sucessos e falahs*/
void *trade(void *arg);

#endif