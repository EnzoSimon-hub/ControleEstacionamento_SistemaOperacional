/*
 * config.h - Leitura do arquivo de configuração (formato chave=valor).
 */
#ifndef CONFIG_H
#define CONFIG_H

#define CONFIG_PADRAO_VAGAS     10
#define CONFIG_PADRAO_INTERVALO 3
#define CONFIG_PADRAO_SENSORES  1

typedef struct {
    int total_vagas;      /* 1 a 1000                         */
    int intervalo_sensor; /* segundos entre leituras, 1 a 60  */
    int sensores_ativos;  /* 1 = sensores ligados ao iniciar  */
} Config;

/* Sempre preenche 'cfg': começa com os padrões e troca pelos valores
 * válidos do arquivo. Problemas são registrados no log (AVISO/ERRO). */
void config_carregar(const char *caminho, Config *cfg);

#endif
