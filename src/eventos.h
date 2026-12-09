/*
 * eventos.h - Tipos de mensagem que circulam nas filas do sistema.
 *
 * A mesma struct Mensagem é usada nos dois canais:
 *   - fila de eventos (sensores/menu -> controlador): usa tipo e origem;
 *   - fila de log (qualquer thread -> logger): usa tipo EVT_LOG e texto.
 */
#ifndef EVENTOS_H
#define EVENTOS_H

typedef enum {
    EVT_ENTRADA,           /* carro chegou na cancela de entrada        */
    EVT_SAIDA,             /* carro passou na cancela de saída          */
    EVT_ALTERNAR_SENSORES, /* comando do menu: pausar/retomar sensores  */
    EVT_ENCERRAR,          /* avisa o consumidor da fila para terminar  */
    EVT_LOG                /* item da fila de log (linha em 'texto')    */
} TipoEvento;

typedef enum {
    ORIGEM_SENSOR,  /* gerado pela thread de sensores */
    ORIGEM_MANUAL,  /* gerado pelo menu (usuário)     */
    ORIGEM_SISTEMA  /* gerado pelo próprio programa   */
} Origem;

typedef struct {
    TipoEvento tipo;
    Origem     origem;
    char       texto[256]; /* só na fila de log: linha já formatada */
} Mensagem;

#endif
