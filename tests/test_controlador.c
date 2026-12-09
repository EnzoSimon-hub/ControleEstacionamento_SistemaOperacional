/*
 * test_controlador.c - Testes do estado e da thread controlador.
 */
#include "util_teste.h"
#include "../src/config.h"
#include "../src/controlador.h"
#include "../src/estado.h"
#include "../src/fila.h"

#define LOG "/tmp/test_estac_controlador_log.txt"

static void enviar(Fila *f, TipoEvento tipo, Origem origem) {
    Mensagem m;
    memset(&m, 0, sizeof m);
    m.tipo = tipo;
    m.origem = origem;
    fila_inserir(f, &m);
}

static void teste_regras_e_cancelas(void) {
    pthread_t tlog, tctl;
    Fila ev;
    Config c = {2, 1, 0};

    log_teste_iniciar(LOG, &tlog);
    estado_iniciar(&c);
    g_tempo_cancela_ms = 10;
    fila_iniciar(&ev);
    assert(pthread_create(&tctl, NULL, controlador_thread, &ev) == 0);

    enviar(&ev, EVT_ENTRADA, ORIGEM_SENSOR);  /* liberado: 1/2 livres  */
    enviar(&ev, EVT_ENTRADA, ORIGEM_MANUAL);  /* liberado: 0/2         */
    enviar(&ev, EVT_ENTRADA, ORIGEM_SENSOR);  /* NEGADO: lotado        */
    enviar(&ev, EVT_SAIDA, ORIGEM_SENSOR);    /* 1/2                   */
    enviar(&ev, EVT_SAIDA, ORIGEM_MANUAL);    /* 2/2                   */
    enviar(&ev, EVT_SAIDA, ORIGEM_MANUAL);    /* ERRO: já está vazio   */
    enviar(&ev, EVT_ALTERNAR_SENSORES, ORIGEM_MANUAL);
    enviar(&ev, EVT_ENCERRAR, ORIGEM_SISTEMA);
    pthread_join(tctl, NULL);

    EstadoVisao v;
    estado_ler(&v);
    assert(v.total_vagas == 2);
    assert(v.vagas_livres == 2);
    assert(v.sensores_ativos == 1);
    assert(v.cancela_entrada == 0);
    assert(v.cancela_saida == 0);

    char *log = log_teste_encerrar(LOG, tlog);
    assert(contar(log, "[ENTRADA]") == 2);
    assert(contar(log, "[NEGADO]") == 1);
    assert(contar(log, "[SAIDA]") == 2);
    assert(contar(log, "[ERRO]") == 1);
    assert(contar(log, "[CANCELA]") == 8);
    assert(contar(log, "[COMANDO]") == 1);
    assert(contar(log, "Carro #1") >= 1);
    assert(contar(log, "Carro #2") >= 1);
    assert(contar(log, "Carro #3") == 0);
    assert(contar(log, "manual") >= 1);
    assert(contar(log, "LOTADO") == 1);
    free(log);

    fila_destruir(&ev);
    estado_destruir();
}

int main(void) {
    teste_regras_e_cancelas();
    unlink(LOG);
    printf("test_controlador: OK\n");
    return 0;
}
