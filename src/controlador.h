/*
 * controlador.h - Thread que atende os eventos e aciona as cancelas.
 */
#ifndef CONTROLADOR_H
#define CONTROLADOR_H

/* Tempo que a cancela fica aberta (ms). Os testes diminuem esse valor. */
extern int g_tempo_cancela_ms;

/* Corpo da thread controlador. arg: ponteiro para a Fila de eventos. */
void *controlador_thread(void *arg);

#endif
