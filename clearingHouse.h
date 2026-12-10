#ifndef CLEARING_HOUSE_H
#define CLEARING_HOUSE_H

/*
 * Executa uma transferência de recursos entre duas contas.
 *
 * traderId: ID do trader que executa a transação.
 * buyerId: ID da conta do comprador.
 * sellerId: ID da conta do vendedor.
 * acaoId: ID da ação transacionada.
 * qnt: quantidade de ações.
 * valor: valor total da transação, em cêntimos.
 *
 * Retorno:
 * 0 - transferência concluída com sucesso.
 * 1 - falha na transferência.
 * 2 - transação abortada ou timeout.
 */
/*Faz a transferencia de recursos entre contas quando á sucesso.
Escreve no Log o seu resultado.
O valor é total da transacao em centimos.
Tranca os saldo e carteira dos dois por ordem de id de conta.
A thread pode ficar á espera que o saldo do comprador seja sufeciente.
0 para sucesso, 1 para falhanço.
Relatorio: int pq assim podemos adicionar razoes de falha se virmos necessidade de tal. Falha se os ids forem iguais*/
int completeTransfer(int traderId, int buyerId, int sellerId, int acaoId, int qnt, long valor);

/*Esta função permite á supervisor acordar um trader que esteja à espera do saldo*/
void clearingHouseAbortWakeup(int traderId);

#endif
