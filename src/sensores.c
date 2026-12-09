/*
 * sensores.c - Thread de sensores (simulados).
 *
 * Tipo de tarefa (item 1.1 do PDF): MONITORAMENTO, periódica.
 * A cada 'intervalo_sensor' segundos simula a leitura dos sensores das
 * cancelas: um carro chegando na entrada ou um carro saindo. O evento é
 * enviado ao controlador pela fila de eventos.
 *
 * A pausa entre leituras usa pthread_cond_timedwait em vez de sleep():
 * espera o intervalo, mas acorda na hora se o programa for encerrado ou
 * se os sensores forem pausados pelo menu. Quando pausada, a thread fica
 * em pthread_cond_wait (não gasta CPU) até ser retomada.
 */
#include "sensores.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "estado.h"
#include "fila.h"

void *sensores_thread(void *arg) {
    Fila *eventos = (Fila *)arg;
    unsigned int semente = (unsigned int)time(NULL);

    pthread_mutex_lock(&g_estado.mutex);
    for (;;) {
        /* Pausado: dorme até ser retomado ou até o encerramento */
        while (g_estado.rodando && !g_estado.sensores_ativos)
            pthread_cond_wait(&g_estado.cond_sensores, &g_estado.mutex);
        if (!g_estado.rodando)
            break;

        /* Espera o intervalo (prazo absoluto = agora + intervalo) */
        struct timespec prazo;
        clock_gettime(CLOCK_REALTIME, &prazo);
        prazo.tv_sec += g_estado.intervalo_sensor;

        int rc = 0;
        while (rc != ETIMEDOUT && g_estado.rodando && g_estado.sensores_ativos)
            rc = pthread_cond_timedwait(&g_estado.cond_sensores, &g_estado.mutex, &prazo);

        /* Acordou por encerramento ou pausa: volta para o topo do laço */
        if (rc != ETIMEDOUT || !g_estado.rodando || !g_estado.sensores_ativos)
            continue;

        int vazio = (g_estado.vagas_livres == g_estado.total_vagas);
        pthread_mutex_unlock(&g_estado.mutex);

        /* "Leitura" do sensor: vazio -> só pode chegar carro; senão 50/50 */
        Mensagem m;
        memset(&m, 0, sizeof m);
        m.origem = ORIGEM_SENSOR;
        m.tipo = (vazio || rand_r(&semente) % 2 == 0) ? EVT_ENTRADA : EVT_SAIDA;
        fila_inserir(eventos, &m); /* sem o mutex do estado travado */

        pthread_mutex_lock(&g_estado.mutex);
    }
    pthread_mutex_unlock(&g_estado.mutex);
    return NULL;
}
