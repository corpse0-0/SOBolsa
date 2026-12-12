#ifndef SUPERVISOR_H
#define SUPERVISOR_H

#include <pthread.h>

/*
É uma função que inicializa todas as estruturas que a supervisor necessita para funcionar
Estas estruturas são:
Mutex de proteção do grafo que impede que duas threads alterem ou consultem simultaneamente a matriz de dependências
Variável de condição que permite acordar a supervisor quando existe uma alteração ou quando é necessário terminar
Matriz de dependências que começa com todos os seus valores iguais a zero, pois nenhum trader está à espera de outro. Ou seja não está dependente de nenhum
Indicadores de abort, que começam porque nenhum trader tem uma transação marcada para cancelamento ainda.
*/
void supervisorInit(void);

/*
Esta função é a principal da thread supervisor pois é responsável por procurar situações de deadlock.
Ela em primeiro lugar aguarda durante um determinado intervalo de tempo, depois consulta a matriz de dependências e executa o algoritmo dfs (Depth-First Search) para procurar algum caso de ciclo.
Se naõ encontrar nenhum ciclo, volta a aguardar e reinicia o processo.
Se encontrar um ou mais ciclos, escolhe um dos traders envolvidos no ciclo e marca esse trader para abortar (o trader recebe o pedido de abort e executa o rollback, libertando assim os recursos que detém) a transação notificando o trader através do callback.
Depois continua a monitorizar o mercado até receber um pedido de terminação.
*/
void *supervisor(void *arg);

/*
Esta função regista que um trader está à espera de um recurso que pertence a outro trader
É através desta função que a supervisor fica a saber quais são as dependências existentes no mercado
Ela recebe dois argumentos waiter que é o ID do trader que está à espera e owner que é o ID do trader que detém o recurso pretendido, e preenche com 1 a posição na matriz de dependências correspondente a esses traders.
Esta função só é chamada quando realmente existe uma dependência e não quando falta dinheiro ou ações, porque nesses caso não existe necessariamente um recurso ocupado por outro trader.
*/
void supervisorRegisterWait(int waiter, int owner);

/*
Esta função elimina as dependências de espera de um trader. OU seja quando um trader deixa de estar à espera de outro, o grafo tem de ser atualizado, e a posição correspondente na matriz de dependências tem de ser colocada a 0.
Ela é chamada quando um trader consegue adquirir o recurso, ou uma transação termina, ou é cancelada, ou se +e realizado um rollback.
*/
void supervisorClearWait(int waiter);

/*
ESta função permite a um trader verificar se a supervisor lhe pediu para cancelar a transação
Ela devolve 0 se não existe pedido de abort e 1 se a supervisor pediu o seu cancelamento.
ESta função é importante para os traders que estiverem àespera que uma certa condição se realize, 
quando acordarem podem verificar se existe um pedido de abort e se existir deixa de executar a sua transação, faz rollback e liberta os recursos que adquiriu.
*/
int supervisorShouldAbort(int traderId);

/*
ESta função informa a supervisor de que o trader já tratou do pedido abort, ou seja, coloca o abortRequest do trader outra vez a zero, o que significa que o pedido foi tratado.
Ela  existe pois se colocarmos o abortRequest logo a zero o trader podia não perceber que tem de cancelar a sua transação.
*/
void supervisorAcknowledgeAbort(int traderId);

/*
ESta função permite que a supervisor consiga acordar um trader que esteja suspenso num variável de condição.
POr exmplo se um trader1 está suspenso através de um pthread_cond_wait() e a supervisor deteta um deadlock e decide que o trader1 tem de fazer rollback.
Como o trader1 ainda está dormecido mesmo que a supervisor altere o abortRequest para 1, o trader continua suspenso e não verifica o pedido.
Assim a supervisor utiliza a função callback que lhe é fornecida pelo clearingHouse.c. ESta função será a responsável or acordar o trader.
Desta maneira o trader é acordao e pode verificar se tem de executar ou não rollback.
*/
void supervisorSetAbortCallback(void (*callback)(int));

/*
Esta função pede à thread supervisor que termine a sua execução.
Como a supervisor trabalha dentro de um ciclo contínuo, quando todos os traders terminarem, já não é necessário que ela continue a monitorizar o mercado.
*/
void supervisorStop(void);

/*
ESta função liberta os mecanismos de sincronização utlizados pela supervisor.
Ao destruir estes mecanismos evitamos deixar os recursos do sistema por libertar.
*/
void supervisorDestroy(void);

#endif
