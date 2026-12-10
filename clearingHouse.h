#ifndef CLEARING_HOUSE_H
#define CLEARING_HOUSE_H


/*Faz a transferencia de recursos entre contas quando á sucesso.
Escreve no Log o seu resultado.
O valor é total da transacao em centimos.
Tranca os saldo e carteira dos dois por ordem de id de conta.
A thread pode ficar á espera que o saldo do comprador seja sufeciente.
0 para sucesso, 1 para falhanço.
Relatorio: int pq assim podemos adicionar razoes de falha se virmos necessidade de tal. Falha se os ids forem iguais*/
int completeTransfer(int traderId, int buyerId, int sellerId, int acaoId, int qnt, long valorvalor);

/*Esta função permite á supervisor acordar um trader que esteja à espera do saldo*/
void clearingHouseWakeTrader(int traderId);

#endif
