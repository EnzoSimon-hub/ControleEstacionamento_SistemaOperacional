/*
 * util_teste.h - Funções auxiliares usadas só pelos testes.
 */
#ifndef UTIL_TESTE_H
#define UTIL_TESTE_H

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/logger.h"

/* Lê o arquivo inteiro para uma string (malloc). NULL se não existir. */
static inline char *ler_arquivo(const char *caminho) {
    FILE *f = fopen(caminho, "r");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    char *buf = malloc((size_t)n + 1);
    assert(buf);
    size_t lidos = fread(buf, 1, (size_t)n, f);
    buf[lidos] = '\0';
    fclose(f);
    return buf;
}

/* Conta quantas vezes 'sub' aparece em 'texto'. */
static inline int contar(const char *texto, const char *sub) {
    int n = 0;
    size_t tam = strlen(sub);
    for (const char *p = strstr(texto, sub); p; p = strstr(p + tam, sub))
        n++;
    return n;
}

/* Apaga o arquivo, abre o log nele e cria a thread logger. */
static inline void log_teste_iniciar(const char *caminho, pthread_t *t) {
    unlink(caminho);
    assert(log_iniciar(caminho) == 0);
    assert(pthread_create(t, NULL, logger_thread, NULL) == 0);
}

/* Encerra o logger e devolve o conteúdo do arquivo de log (malloc). */
static inline char *log_teste_encerrar(const char *caminho, pthread_t t) {
    log_encerrar();
    pthread_join(t, NULL);
    log_finalizar();
    return ler_arquivo(caminho);
}

#endif
