/*
 * estado.c - Estado global do estacionamento.
 *
 * O mutex evita, por exemplo, que o menu leia o contador de vagas no
 * meio de uma alteração do controlador, e que o estado fique
 * inconsistente (vagas negativas ou acima do total).
 */
#include "estado.h"

Estado g_estado;

void estado_iniciar(const Config *cfg) {
    g_estado.total_vagas = cfg->total_vagas;
    g_estado.vagas_livres = cfg->total_vagas;
    g_estado.cancela_entrada = 0;
    g_estado.cancela_saida = 0;
    g_estado.sensores_ativos = cfg->sensores_ativos;
    g_estado.rodando = 1;
    g_estado.proximo_carro = 1;
    g_estado.intervalo_sensor = cfg->intervalo_sensor;
    pthread_mutex_init(&g_estado.mutex, NULL);
    pthread_cond_init(&g_estado.cond_sensores, NULL);
}

void estado_destruir(void) {
    pthread_mutex_destroy(&g_estado.mutex);
    pthread_cond_destroy(&g_estado.cond_sensores);
}

void estado_ler(EstadoVisao *v) {
    pthread_mutex_lock(&g_estado.mutex);
    v->total_vagas = g_estado.total_vagas;
    v->vagas_livres = g_estado.vagas_livres;
    v->cancela_entrada = g_estado.cancela_entrada;
    v->cancela_saida = g_estado.cancela_saida;
    v->sensores_ativos = g_estado.sensores_ativos;
    pthread_mutex_unlock(&g_estado.mutex);
}
