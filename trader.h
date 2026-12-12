#ifndef TRADER_H
#define TRADER_H

#ifndef MIN_OPERACOES
#define MIN_OPERACOES 10
#endif

#ifndef MAX_OPERACOES
#define MAX_OPERACOES 200
#endif

/*recebe o endereço do id da trader,escolhe aleatoriamente se vai comprar ou vender, escolhe outro trader aleatorio, escolhe a acao e quantidade e chama completeTransfer e escreve o resultado no logger
Repete-se n vezes e escreve um resumo de sucessos e falahs*/
void *trade(void *arg);

#endif