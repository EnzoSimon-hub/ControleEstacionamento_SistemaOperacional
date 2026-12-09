/*
 * controlador.c - Thread controlador.
 *
 * Tipo de tarefa (item 1.1 do PDF): ATUAÇÃO, reativa a eventos.
 * Fica bloqueada na fila de eventos (sem gastar CPU). Para cada evento,
 * aplica a regra do estacionamento e aciona a cancela correspondente.
 *
 * Política de atendimento (item 1.2): FIFO. Sensores e menu colocam os
 * eventos na mesma fila e só esta thread os consome, na ordem de chegada.
 * Assim as decisões sobre as vagas nunca acontecem ao mesmo tempo.
 *
 * É a única thread que altera vagas, cancelas e sensores_ativos.
 * O log é sempre chamado com o mutex do estado SOLTO (usando cópias dos
 * valores), para nunca segurar dois mutexes ao mesmo tempo.
 */
#include "controlador.h"

#include <time.h>

#include "estado.h"
#include "fila.h"
#include "logger.h"

int g_tempo_cancela_ms = 1000;

static const char *nome_origem(Origem o) {
    return (o == ORIGEM_MANUAL) ? "manual" : "sensor";
}

/* Abre a cancela, espera o carro passar e fecha. */
static void acionar_cancela(int *cancela, const char *nome) {
    pthread_mutex_lock(&g_estado.mutex);
    *cancela = 1;
    pthread_mutex_unlock(&g_estado.mutex);
    log_registrar("CANCELA", "Cancela de %s ABERTA", nome);

    /* Pausa sem o mutex: o menu continua podendo ler o estado.
     * Eventos que chegarem agora esperam na fila (fila da cancela). */
    struct timespec ts;
    ts.tv_sec = g_tempo_cancela_ms / 1000;
    ts.tv_nsec = (long)(g_tempo_cancela_ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);

    pthread_mutex_lock(&g_estado.mutex);
    *cancela = 0;
    pthread_mutex_unlock(&g_estado.mutex);
    log_registrar("CANCELA", "Cancela de %s FECHADA", nome);
}

static void tratar_entrada(Origem origem) {
    int liberado = 0, id = 0, livres, total;

    pthread_mutex_lock(&g_estado.mutex);
    if (g_estado.vagas_livres > 0) {
        g_estado.vagas_livres--;
        id = g_estado.proximo_carro++;
        liberado = 1;
    }
    livres = g_estado.vagas_livres;
    total = g_estado.total_vagas;
    pthread_mutex_unlock(&g_estado.mutex);

    if (liberado) {
        log_registrar("ENTRADA", "Carro #%d liberado (%s) - vagas livres %d/%d",
                      id, nome_origem(origem), livres, total);
        acionar_cancela(&g_estado.cancela_entrada, "entrada");
    } else {
        log_registrar("NEGADO", "Carro barrado na entrada (%s): estacionamento LOTADO (%d/%d)",
                      nome_origem(origem), total, total);
    }
}

static void tratar_saida(Origem origem) {
    int ok = 0, livres, total;

    pthread_mutex_lock(&g_estado.mutex);
    if (g_estado.vagas_livres < g_estado.total_vagas) {
        g_estado.vagas_livres++;
        ok = 1;
    }
    livres = g_estado.vagas_livres;
    total = g_estado.total_vagas;
    pthread_mutex_unlock(&g_estado.mutex);

    if (ok) {
        log_registrar("SAIDA", "Carro saiu (%s) - vagas livres %d/%d",
                      nome_origem(origem), livres, total);
        acionar_cancela(&g_estado.cancela_saida, "saída");
    } else {
        log_registrar("ERRO", "Saída (%s) com estacionamento vazio - ignorada",
                      nome_origem(origem));
    }
}

static void alternar_sensores(void) {
    int ativos;

    pthread_mutex_lock(&g_estado.mutex);
    g_estado.sensores_ativos = !g_estado.sensores_ativos;
    ativos = g_estado.sensores_ativos;
    pthread_cond_signal(&g_estado.cond_sensores); /* acorda a thread sensores */
    pthread_mutex_unlock(&g_estado.mutex);

    log_registrar("COMANDO", "Sensores %s", ativos ? "retomados" : "pausados");
}

void *controlador_thread(void *arg) {
    Fila *eventos = (Fila *)arg;
    Mensagem m;

    for (;;) {
        fila_remover(eventos, &m); /* bloqueia até chegar um evento */
        switch (m.tipo) {
        case EVT_ENTRADA:           tratar_entrada(m.origem); break;
        case EVT_SAIDA:             tratar_saida(m.origem);   break;
        case EVT_ALTERNAR_SENSORES: alternar_sensores();      break;
        case EVT_ENCERRAR:          return NULL;
        default:                    break;
        }
    }
}
