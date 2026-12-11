/*Trabalho realizado por
Beatriz Lopes 132384
Matilde Moreira 132357 */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "types.h"
#include "logger.h"
#include "mercado.h"
#include "trader.h"
#include "clearingHouse.h"
#include "supervisor.h"

int main(void) {

/* Cria e inicializa o logger. */
    createLogger("testelog.txt");

/* Inicializa o mercado e as contas. */
    createMercado();

/* Inicializa a supervisora. */
    supervisorInit();

/* Regista a função que acorda um trader quando recebe um pedido de abort. */
    supervisorSetAbortCallback(clearingHouseAbortWakeup);

/* Cria a thread supervisora. */
    pthread_t supervisorThread;

    if (pthread_create(&supervisorThread, NULL, supervisor, NULL) != 0) {
        fprintf(stderr, "Erro ao criar a thread supervisora.\n");

        supervisorDestroy();
        destroyMercado();
        closeLogger();

        return EXIT_FAILURE;
    }

/* Mostra o estado inicial do mercado. */
    calculadoraMercado();

/* Cria as threads dos traders. */
    pthread_t threads[NUM_TRADERS];
    int ids[NUM_TRADERS];
    int threadsCriadas = 0;
    int erroCriacao = 0;

    for (int i = 0; i < NUM_TRADERS; i++) {

        ids[i] = i;

        if (pthread_create(&threads[i], NULL, trade, &ids[i]) != 0) {
            fprintf(stderr, "Erro ao criar a thread do trader %d.\n", i);
            erroCriacao = 1;
            break;
        }

        threadsCriadas++;
    }

/* Espera que todos os traders criados terminem. */
    for (int i = 0; i < threadsCriadas; i++) {
        pthread_join(threads[i], NULL);
    }

/* Para a supervisora depois de todos os traders terminarem. */
    supervisorStop();
    pthread_join(supervisorThread, NULL);

/* Mostra o estado final do mercado. */
    calculadoraMercado();

/* Destrói os recursos utilizados. */
    supervisorDestroy();
    destroyMercado();
    closeLogger();

    if (erroCriacao) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
