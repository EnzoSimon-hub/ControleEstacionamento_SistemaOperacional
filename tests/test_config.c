/*
 * test_config.c - Testes da leitura do arquivo de configuração (src/config.c).
 */
#include "util_teste.h"
#include "../src/config.h"

#define LOG "/tmp/test_estac_config_log.txt"
#define CFG "/tmp/test_estac_config.txt"

/* Grava 'conteudo' em CFG, carrega a config e devolve o log gerado. */
static char *carregar(const char *conteudo, Config *c) {
    FILE *f = fopen(CFG, "w");
    assert(f);
    fputs(conteudo, f);
    fclose(f);

    pthread_t t;
    log_teste_iniciar(LOG, &t);
    config_carregar(CFG, c);
    return log_teste_encerrar(LOG, t);
}

static void teste_valido(void) {
    Config c;
    char *log = carregar("# comentario\n\n  total_vagas = 5 \nintervalo_sensor=2\nsensores_ativos=0\n", &c);
    assert(c.total_vagas == 5 && c.intervalo_sensor == 2 && c.sensores_ativos == 0);
    assert(contar(log, "[AVISO]") == 0);
    assert(contar(log, "[CONFIG]") == 1);
    assert(contar(log, "total_vagas=5") == 1);
    free(log);
}

static void teste_crlf(void) {
    Config c;
    char *log = carregar("total_vagas=7\r\nintervalo_sensor=4\r\nsensores_ativos=1\r\n", &c);
    assert(c.total_vagas == 7 && c.intervalo_sensor == 4 && c.sensores_ativos == 1);
    assert(contar(log, "[AVISO]") == 0);
    free(log);
}

static void teste_invalidos(void) {
    Config c;
    char *log = carregar("total_vagas=-5\nintervalo_sensor=abc\nsensores_ativos=2\n", &c);
    assert(c.total_vagas == 10 && c.intervalo_sensor == 3 && c.sensores_ativos == 1);
    assert(contar(log, "[AVISO]") == 3);
    free(log);
}

/* Carrega uma única linha e devolve a config resultante. */
static Config uma_linha(const char *linha) {
    Config c;
    free(carregar(linha, &c));
    return c;
}

static void teste_limites(void) {
    assert(uma_linha("total_vagas=1000\n").total_vagas == 1000);
    assert(uma_linha("total_vagas=1001\n").total_vagas == 10);
    assert(uma_linha("total_vagas=5x\n").total_vagas == 10);
    assert(uma_linha("intervalo_sensor=60\n").intervalo_sensor == 60);
    assert(uma_linha("intervalo_sensor=0\n").intervalo_sensor == 3);
}

static void teste_linhas_estranhas(void) {
    Config c;
    char *log = carregar("cor=azul\nlinha sem igual\ntotal_vagas=\n", &c);
    assert(c.total_vagas == 10 && c.intervalo_sensor == 3 && c.sensores_ativos == 1);
    assert(contar(log, "[AVISO]") == 3);
    assert(contar(log, "cor") >= 1);
    free(log);
}

static void teste_arquivo_inexistente(void) {
    Config c;
    pthread_t t;
    log_teste_iniciar(LOG, &t);
    config_carregar("/tmp/nao_existe_estac.txt", &c);
    char *log = log_teste_encerrar(LOG, t);
    assert(c.total_vagas == 10 && c.intervalo_sensor == 3 && c.sensores_ativos == 1);
    assert(contar(log, "[ERRO]") == 1);
    assert(contar(log, "[CONFIG]") == 1);
    free(log);
}

int main(void) {
    teste_valido();
    teste_crlf();
    teste_invalidos();
    teste_limites();
    teste_linhas_estranhas();
    teste_arquivo_inexistente();
    unlink(LOG);
    unlink(CFG);
    printf("test_config: OK\n");
    return 0;
}
