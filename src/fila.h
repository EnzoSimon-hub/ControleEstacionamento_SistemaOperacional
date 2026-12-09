/*
 * fila.h - Fila produtor-consumidor (buffer circular de tamanho fixo).
 *
 * Várias threads podem inserir e remover ao mesmo tempo.
 * fila_inserir bloqueia se a fila estiver cheia;
 * fila_remover bloqueia se a fila estiver vazia.
 */
#ifndef FILA_H
#define FILA_H

#include <pthread.h>
#include "eventos.h"

#define FILA_CAPACIDADE 32

typedef struct {
    Mensagem        itens[FILA_CAPACIDADE];
    int             inicio;    /* posição do próximo item a remover  */
    int             fim;       /* posição onde o próximo item entra  */
    int             qtd;       /* quantos itens há na fila           */
    pthread_mutex_t mutex;     /* protege inicio, fim e qtd          */
    pthread_cond_t  nao_vazia; /* sinalizada quando entra um item    */
    pthread_cond_t  nao_cheia; /* sinalizada quando sai um item      */
} Fila;

void fila_iniciar(Fila *f);
void fila_destruir(Fila *f);
void fila_inserir(Fila *f, const Mensagem *m);
void fila_remover(Fila *f, Mensagem *m);

#endif
