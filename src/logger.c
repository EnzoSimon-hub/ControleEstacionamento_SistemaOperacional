/*
 * logger.c - Thread de log.
 *
 * Tipo de tarefa (item 1.1 do PDF): SERVIÇO, reativa.
 * Fica bloqueada na fila de log e grava cada linha recebida em log.txt.
 *
 * Por que uma thread só para isso: só ela escreve no arquivo, então as
 * linhas de threads diferentes nunca se misturam no meio, e quem gera o
 * evento não fica esperando o disco.
 *
 * Segurança: o arquivo é criado com permissão 0600 (só o dono lê e
 * escreve). O fchmod garante isso mesmo se o arquivo já existia com
 * outra permissão.
 */
#include "logger.h"

#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "fila.h"

static Fila  g_fila_log;      /* linhas esperando para serem gravadas */
static FILE *g_arquivo = NULL;
static int   g_ativo = 0;     /* 1 entre log_iniciar e log_finalizar  */

int log_iniciar(const char *caminho) {
    int fd = open(caminho, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (fd < 0)
        return -1;
    fchmod(fd, 0600);

    g_arquivo = fdopen(fd, "a");
    if (!g_arquivo) {
        close(fd);
        return -1;
    }
    fila_iniciar(&g_fila_log);
    g_ativo = 1;
    return 0;
}

void *logger_thread(void *arg) {
    (void)arg;
    Mensagem m;
    for (;;) {
        fila_remover(&g_fila_log, &m); /* bloqueia até chegar uma linha */
        if (m.tipo == EVT_ENCERRAR)
            break;
        fputs(m.texto, g_arquivo);
        fflush(g_arquivo); /* aparece na hora no 'tail -f log.txt' */
    }
    return NULL;
}

void log_registrar(const char *tipo, const char *fmt, ...) {
    if (!g_ativo)
        return;

    Mensagem m;
    memset(&m, 0, sizeof m);
    m.tipo = EVT_LOG;
    m.origem = ORIGEM_SISTEMA;

    /* Prefixo com data/hora e tipo */
    char data[32];
    time_t agora = time(NULL);
    struct tm tm_local;
    localtime_r(&agora, &tm_local);
    strftime(data, sizeof data, "%Y-%m-%d %H:%M:%S", &tm_local);
    int n = snprintf(m.texto, sizeof m.texto, "[%s] [%s] ", data, tipo);

    /* Mensagem; reserva 1 byte para o '\n' final */
    va_list args;
    va_start(args, fmt);
    vsnprintf(m.texto + n, sizeof m.texto - (size_t)n - 1, fmt, args);
    va_end(args);

    size_t tam = strlen(m.texto);
    m.texto[tam] = '\n';
    m.texto[tam + 1] = '\0';

    fila_inserir(&g_fila_log, &m);
}

void log_encerrar(void) {
    Mensagem m;
    memset(&m, 0, sizeof m);
    m.tipo = EVT_ENCERRAR;
    fila_inserir(&g_fila_log, &m);
}

void log_finalizar(void) {
    g_ativo = 0;
    if (g_arquivo) {
        fclose(g_arquivo);
        g_arquivo = NULL;
    }
    fila_destruir(&g_fila_log);
}
