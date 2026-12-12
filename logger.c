#include "logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

static FILE *logger; //ponteiro para o ficheiro onde vão ser guardadas as mensagens
static pthread_mutex_t mutexLog; //mutex responsável por controlar o acesso ao ficheiro

/*Cria o ficheiro de log e inicializa o mutex.
Se fopen falhar stderr e exit(EXIT_FAILURE)*/
void createLogger(const char *filename){
    logger = fopen(filename, "a"); //se o ficheiro não existir é criado
    if(logger == NULL){
        perror("Erro ao abrir o ficheiro de log");
        exit(EXIT_FAILURE);
    }

    if(pthread_mutex_init(&mutexLog, NULL) != 0){
        fprintf(stderr, "Erro ao inicializar o mutex\n");
        fclose(logger);
        exit(EXIT_FAILURE);        
    }
 
}

/*Recebe a mensegem a escrever.
Pode ser chamada por mais que uma thread ao mesmo tempo.*/ 
void writeLog(const char *mensagem){
    if(logger == NULL){
        perror("Erro: o ficheiro nao existe ou esta fechado.");
        exit(EXIT_FAILURE);
    }

    //Tempo atual
    time_t loggedTime = time(NULL);
    struct tm hora_local;
    if (localtime_r(&loggedTime, &hora_local) == NULL) {
        perror("Erro ao obter a hora local");
        exit(EXIT_FAILURE);
    }
    
    //TimeStamp
    char timestamp[64];
    if (strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &hora_local) == 0) {
        fprintf(stderr, "Buffer demasiado pequeno para o timestamp\n");
        exit(EXIT_FAILURE);
    }

    //lock depois do timestamp para ficar com a hora real da operação
    pthread_mutex_lock(&mutexLog);

    //Escreve no ficheiro
    int line = fprintf(logger, "[%s] : %s\n", timestamp, mensagem);
    if(line < 0){
        perror("Erro ao escrever no ficheiro de log");
        exit(EXIT_FAILURE);
    }

    //Descarrega os dados para o ficheiro
    fflush(logger);
    //Liberta o mutex
    pthread_mutex_unlock(&mutexLog);
}


//Fecha o ficheiro e destroi o mutex
void closeLogger(void) {
    if (logger == NULL) {
        fprintf(stderr, "O logger nao existe/ nao foi criado\n");
        exit(EXIT_FAILURE);
    }

    //Impede que outra thread escreva enquanto fechamos o ficheiro.
    pthread_mutex_lock(&mutexLog);

    fclose(logger);
    logger = NULL;
    //Liberta o mutex
    pthread_mutex_unlock(&mutexLog);

    //O mutex só é destruído depois de deixar de ser utilizado.
    pthread_mutex_destroy(&mutexLog);
}
