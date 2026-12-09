/*
 * sensores.h - Thread que simula os sensores das cancelas.
 */
#ifndef SENSORES_H
#define SENSORES_H

/* Corpo da thread sensores. arg: ponteiro para a Fila de eventos. */
void *sensores_thread(void *arg);

#endif
