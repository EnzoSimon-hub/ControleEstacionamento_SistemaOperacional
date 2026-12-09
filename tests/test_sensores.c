/*
 * test_sensores.c - Testes da thread de sensores (periódica).
 */
#include <time.h>

#include "util_teste.h"
#include "../src/config.h"
#include "../src/estado.h"
#include "../src/fila.h"
#include "../src/sensores.h"

#define LOG "/tmp/test_estac_sensores_log.txt"

static Fila g_ev;

static void dormir_ms(long ms) {
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

static int qtd_na_fila(void) {
    pthread_mutex_lock(&g_ev.mutex);
    int n = g_ev.qtd;
    pthread_mutex_unlock(&g_ev.mutex);
    return n;
}

static void esvaziar(void) {
    Mensagem m;
    while (qtd_na_fila() > 0)
        fila_remover(&g_ev, &m);
}

static void teste_periodicidade(void) {
    dormir_ms(2500);
    int n = qtd_na_fila();
    assert(n >= 2 && n <= 3);

    Mensagem m;
    fila_remover(&g_ev, &m);
    assert(m.tipo == EVT_ENTRADA); /* estacionamento vazio: só entrada */
    assert(m.origem == ORIGEM_SENSOR);
    esvaziar();
}

static void teste_pausa(void) {
    pthread_mutex_lock(&g_estado.mutex);
    g_estado.sensores_ativos = 0;
    pthread_cond_signal(&g_estado.cond_sensores);
    pthread_mutex_unlock(&g_estado.mutex);

    esvaziar(); /* algum evento gerado antes da pausa */
    dormir_ms(2200);
    assert(qtd_na_fila() == 0);
}

static void teste_encerramento_rapido(pthread_t t) {
    struct timespec ini, fim;
    clock_gettime(CLOCK_MONOTONIC, &ini);

    pthread_mutex_lock(&g_estado.mutex);
    g_estado.rodando = 0;
    pthread_cond_broadcast(&g_estado.cond_sensores);
    pthread_mutex_unlock(&g_estado.mutex);
    pthread_join(t, NULL);

    clock_gettime(CLOCK_MONOTONIC, &fim);
    double s = (double)(fim.tv_sec - ini.tv_sec) + (double)(fim.tv_nsec - ini.tv_nsec) / 1e9;
    assert(s < 0.5);
}

int main(void) {
    pthread_t tlog, tsen;
    Config c = {3, 1, 1};

    log_teste_iniciar(LOG, &tlog);
    estado_iniciar(&c);
    fila_iniciar(&g_ev);
    assert(pthread_create(&tsen, NULL, sensores_thread, &g_ev) == 0);

    teste_periodicidade();
    teste_pausa();
    teste_encerramento_rapido(tsen);

    free(log_teste_encerrar(LOG, tlog));
    fila_destruir(&g_ev);
    estado_destruir();
    unlink(LOG);
    printf("test_sensores: OK\n");
    return 0;
}
