/*
 * estado.h - Estado global do estacionamento, compartilhado entre threads.
 *
 * Regra: só o controlador ALTERA vagas, cancelas e sensores_ativos;
 * a main altera 'rodando' no encerramento. Todo acesso é feito com o mutex.
 */
#ifndef ESTADO_H
#define ESTADO_H

#include <pthread.h>
#include "config.h"

typedef struct {
    int total_vagas;
    int vagas_livres;
    int cancela_entrada;   /* 0 = FECHADA, 1 = ABERTA              */
    int cancela_saida;     /* 0 = FECHADA, 1 = ABERTA              */
    int sensores_ativos;   /* 1 = gerando eventos, 0 = pausado     */
    int rodando;           /* 0 = encerramento solicitado          */
    int proximo_carro;     /* número do próximo carro que entrar   */
    int intervalo_sensor;  /* segundos entre leituras dos sensores */
    pthread_mutex_t mutex;         /* protege todos os campos acima       */
    pthread_cond_t  cond_sensores; /* acorda os sensores (retomar/fim)    */
} Estado;

/* Cópia só dos campos que o menu mostra (sem mutex). */
typedef struct {
    int total_vagas;
    int vagas_livres;
    int cancela_entrada;
    int cancela_saida;
    int sensores_ativos;
} EstadoVisao;

extern Estado g_estado;

void estado_iniciar(const Config *cfg);
void estado_destruir(void);
void estado_ler(EstadoVisao *v); /* copia os campos com o mutex travado */

#endif
