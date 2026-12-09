/*
 * test_logger.c - Testes do logger (src/logger.c).
 * Usa /tmp porque /mnt/c (WSL) não guarda permissões Unix.
 */
#include <sys/stat.h>

#include "util_teste.h"

#define CAMINHO "/tmp/test_estac_log.txt"

static void teste_formato(void) {
    pthread_t t;
    log_teste_iniciar(CAMINHO, &t);
    log_registrar("ENTRADA", "Carro #%d liberado", 7);
    log_registrar("AVISO", "x");
    char *log = log_teste_encerrar(CAMINHO, t);

    assert(log);
    assert(contar(log, "\n") == 2);

    int a, mes, d, h, min, s;
    char tipo[16], msg[256];
    int campos = sscanf(log, "[%4d-%2d-%2d %2d:%2d:%2d] [%15[^]]] %255[^\n]",
                        &a, &mes, &d, &h, &min, &s, tipo, msg);
    assert(campos == 8);
    assert(strcmp(tipo, "ENTRADA") == 0);
    assert(strcmp(msg, "Carro #7 liberado") == 0);
    free(log);
}

static void teste_permissao_e_append(void) {
    FILE *f = fopen(CAMINHO, "w");
    assert(f);
    fputs("antigo\n", f);
    fclose(f);
    chmod(CAMINHO, 0644);

    pthread_t t;
    assert(log_iniciar(CAMINHO) == 0);
    assert(pthread_create(&t, NULL, logger_thread, NULL) == 0);
    log_registrar("INICIO", "nova linha");
    char *log = log_teste_encerrar(CAMINHO, t);

    struct stat st;
    assert(stat(CAMINHO, &st) == 0);
    assert((st.st_mode & 0777) == 0600);
    assert(strncmp(log, "antigo\n", 7) == 0);
    assert(contar(log, "\n") == 2);
    free(log);
}

static void teste_falha_abrir(void) {
    assert(log_iniciar("/diretorio_inexistente/x.txt") == -1);
}

int main(void) {
    teste_formato();
    teste_permissao_e_append();
    teste_falha_abrir();
    unlink(CAMINHO);
    printf("test_logger: OK\n");
    return 0;
}
