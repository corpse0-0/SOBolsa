#ifndef LOGGER_H
#define LOGGER_H

/*Cria o ficheiro de log e inicializa o mutex.
Se fopen falhar stderr e exit(EXIT_FAILURE)*/
void createLogger(const char *filename);

/*Recebe a mensegem a escrever.
Pode ser chamada por mais que uma thread ao mesmo tempo.*/ 

/*Cenas para o relatorio: Lê a hora antes de dar lock ao mutex.
Dá lock ao mutex, escreve a mensagem com timestamp, dá fflush, unlock do mutex*/
void writeLog(const char *mensagem);

/*Fecha o ficheiro e destroi o mutex.
Chamar apenas depois de todas as threads fazerem join.*/
void closeLogger(void);

#endif