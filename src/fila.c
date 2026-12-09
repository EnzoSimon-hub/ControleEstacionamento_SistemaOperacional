/*
 * fila.c - Fila produtor-consumidor usada para comunicação entre threads.
 *
 * Mecanismos de sincronização e o problema que cada um evita:
 *   - mutex:      duas threads mexendo em inicio/fim/qtd ao mesmo tempo
 *                 (condição de corrida -> itens perdidos ou duplicados);
 *   - nao_vazia:  o consumidor dorme enquanto não há itens, em vez de
 *                 ficar testando a fila em laço (espera ocupada);
 *   - nao_cheia:  o produtor dorme quando a fila lota, em vez de
 *                 sobrescrever um item que ainda não foi lido.
 *
 * As esperas usam 'while' e não 'if' porque pthread_cond_wait pode
 * retornar sem que a condição seja verdadeira (despertar espúrio).
 */
#include "fila.h"

void fila_iniciar(Fila *f) {
    f->inicio = 0;
    f->fim = 0;
    f->qtd = 0;
    pthread_mutex_init(&f->mutex, NULL);
    pthread_cond_init(&f->nao_vazia, NULL);
    pthread_cond_init(&f->nao_cheia, NULL);
}

void fila_destruir(Fila *f) {
    pthread_mutex_destroy(&f->mutex);
    pthread_cond_destroy(&f->nao_vazia);
    pthread_cond_destroy(&f->nao_cheia);
}

void fila_inserir(Fila *f, const Mensagem *m) {
    pthread_mutex_lock(&f->mutex);
    while (f->qtd == FILA_CAPACIDADE)
        pthread_cond_wait(&f->nao_cheia, &f->mutex);

    f->itens[f->fim] = *m;
    f->fim = (f->fim + 1) % FILA_CAPACIDADE;
    f->qtd++;

    pthread_cond_signal(&f->nao_vazia); /* acorda um consumidor */
    pthread_mutex_unlock(&f->mutex);
}

void fila_remover(Fila *f, Mensagem *m) {
    pthread_mutex_lock(&f->mutex);
    while (f->qtd == 0)
        pthread_cond_wait(&f->nao_vazia, &f->mutex);

    *m = f->itens[f->inicio];
    f->inicio = (f->inicio + 1) % FILA_CAPACIDADE;
    f->qtd--;

    pthread_cond_signal(&f->nao_cheia); /* acorda um produtor */
    pthread_mutex_unlock(&f->mutex);
}
