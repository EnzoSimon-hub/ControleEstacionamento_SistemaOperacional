/*
 * test_fila.c - Testes da fila produtor-consumidor (src/fila.c).
 */
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/fila.h"

#define POR_PRODUTOR 1000

static Fila g_fila;

static void teste_ordem_fifo(void) {
    Fila f;
    Mensagem m;
    const char *textos[] = {"a", "b", "c"};

    fila_iniciar(&f);
    for (int i = 0; i < 3; i++) {
        memset(&m, 0, sizeof m);
        m.tipo = EVT_LOG;
        snprintf(m.texto, sizeof m.texto, "%s", textos[i]);
        fila_inserir(&f, &m);
    }
    for (int i = 0; i < 3; i++) {
        fila_remover(&f, &m);
        assert(strcmp(m.texto, textos[i]) == 0);
    }
    assert(f.qtd == 0);
    fila_destruir(&f);
}

/* Cada produtor insere POR_PRODUTOR mensagens numeradas, com origem = seu id. */
static void *produtor(void *arg) {
    Origem id = *(Origem *)arg;
    Mensagem m;
    for (int i = 0; i < POR_PRODUTOR; i++) {
        memset(&m, 0, sizeof m);
        m.tipo = EVT_ENTRADA;
        m.origem = id;
        snprintf(m.texto, sizeof m.texto, "%d", i);
        fila_inserir(&g_fila, &m);
    }
    return NULL;
}

static void teste_produtor_consumidor(void) {
    pthread_t t[2];
    Origem ids[2] = {ORIGEM_SENSOR, ORIGEM_MANUAL};
    int recebidos[2] = {0, 0};
    int ultimo[2] = {-1, -1};
    Mensagem m;

    fila_iniciar(&g_fila);
    for (int i = 0; i < 2; i++)
        assert(pthread_create(&t[i], NULL, produtor, &ids[i]) == 0);

    /* 2000 > FILA_CAPACIDADE: os produtores precisam bloquear em nao_cheia. */
    for (int i = 0; i < 2 * POR_PRODUTOR; i++) {
        fila_remover(&g_fila, &m);
        int p = (m.origem == ORIGEM_SENSOR) ? 0 : 1;
        int n = atoi(m.texto);
        assert(n > ultimo[p]); /* nada duplicado, ordem preservada */
        ultimo[p] = n;
        recebidos[p]++;
    }
    for (int i = 0; i < 2; i++)
        pthread_join(t[i], NULL);

    assert(recebidos[0] == POR_PRODUTOR);
    assert(recebidos[1] == POR_PRODUTOR);
    assert(g_fila.qtd == 0);
    fila_destruir(&g_fila);
}

int main(void) {
    teste_ordem_fifo();
    teste_produtor_consumidor();
    printf("test_fila: OK\n");
    return 0;
}
