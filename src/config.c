/*
 * config.c - Leitura e validação do arquivo de configuração.
 *
 * Formato: uma "chave=valor" por linha; linhas vazias e começadas por '#'
 * são ignoradas. Espaços e '\r' (arquivo salvo no Windows) são removidos.
 *
 * Segurança/robustez: nenhum valor é aceito sem conferir se é um número
 * inteiro completo e dentro da faixa. Valor inválido não derruba o
 * programa: fica o padrão e um AVISO vai para o log.
 */
#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "logger.h"

/* Remove espaços, tabs, '\r' e '\n' do começo e do fim (altera 's'). */
static char *aparar(char *s) {
    while (*s && isspace((unsigned char)*s))
        s++;
    char *fim = s + strlen(s);
    while (fim > s && isspace((unsigned char)fim[-1]))
        fim--;
    *fim = '\0';
    return s;
}

/* Converte 's' para inteiro em [min, max]. Retorna 1 se válido, 0 se não. */
static int converter_int(const char *s, int min, int max, int *saida) {
    char *endptr;
    errno = 0;
    long v = strtol(s, &endptr, 10);
    if (endptr == s || *endptr != '\0' || errno == ERANGE)
        return 0; /* vazio, lixo depois do número ou estouro */
    if (v < min || v > max)
        return 0;
    *saida = (int)v;
    return 1;
}

/* Aplica uma chave lida do arquivo; registra AVISO se algo estiver errado. */
static void aplicar(Config *cfg, const char *chave, const char *valor) {
    int *destino;
    int min, max;

    if (strcmp(chave, "total_vagas") == 0) {
        destino = &cfg->total_vagas; min = 1; max = 1000;
    } else if (strcmp(chave, "intervalo_sensor") == 0) {
        destino = &cfg->intervalo_sensor; min = 1; max = 60;
    } else if (strcmp(chave, "sensores_ativos") == 0) {
        destino = &cfg->sensores_ativos; min = 0; max = 1;
    } else {
        log_registrar("AVISO", "Config: chave desconhecida '%.40s' ignorada", chave);
        return;
    }

    if (!converter_int(valor, min, max, destino))
        log_registrar("AVISO", "Config: valor inválido para %s ('%.40s'), usando padrão %d (faixa %d-%d)",
                      chave, valor, *destino, min, max);
}

void config_carregar(const char *caminho, Config *cfg) {
    cfg->total_vagas = CONFIG_PADRAO_VAGAS;
    cfg->intervalo_sensor = CONFIG_PADRAO_INTERVALO;
    cfg->sensores_ativos = CONFIG_PADRAO_SENSORES;

    FILE *f = fopen(caminho, "r");
    if (!f) {
        log_registrar("ERRO", "Config: não foi possível abrir '%.80s', usando valores padrão", caminho);
    } else {
        char linha[256];
        int num = 0;
        while (fgets(linha, sizeof linha, f)) {
            num++;
            char *s = aparar(linha);
            if (*s == '\0' || *s == '#')
                continue;

            char *igual = strchr(s, '=');
            if (!igual) {
                log_registrar("AVISO", "Config: linha %d sem '=' ignorada: '%.40s'", num, s);
                continue;
            }
            *igual = '\0';
            aplicar(cfg, aparar(s), aparar(igual + 1));
        }
        fclose(f);
    }

    log_registrar("CONFIG", "total_vagas=%d intervalo_sensor=%d sensores_ativos=%d",
                  cfg->total_vagas, cfg->intervalo_sensor, cfg->sensores_ativos);
}
