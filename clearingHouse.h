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
int completeTransfer(int traderId, int buyerId, int sellerId, int acaoId, int qnt, long valor);

/*Esta função permite á supervisor acordar um trader que esteja à espera do saldo*/
void clearingHouseAbortWakeup(int traderId);

#endif
