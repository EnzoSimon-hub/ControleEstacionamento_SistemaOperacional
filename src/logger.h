/*
 * logger.h - Registro de eventos em arquivo (log.txt).
 *
 * Qualquer thread chama log_registrar(); a linha formatada vai para uma
 * fila e a thread logger é a única que escreve no arquivo.
 */
#ifndef LOGGER_H
#define LOGGER_H

/* Abre (ou cria) o arquivo de log com permissão 0600 e prepara a fila.
 * Retorna 0 em caso de sucesso, -1 se não conseguiu abrir o arquivo. */
int log_iniciar(const char *caminho);

/* Corpo da thread logger (arg não é usado). */
void *logger_thread(void *arg);

/* Monta "[AAAA-MM-DD HH:MM:SS] [TIPO] mensagem" e envia ao logger. */
void log_registrar(const char *tipo, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

/* Pede para a thread logger terminar (depois de gravar o que já recebeu). */
void log_encerrar(void);

/* Depois do pthread_join do logger: fecha o arquivo e libera a fila. */
void log_finalizar(void);

#endif
