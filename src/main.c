/*
 * main.c - "Núcleo" do mini SO: inicialização, menu e encerramento.
 *
 * Tipo de tarefa (item 1.1 do PDF): SERVIÇO (interface com o usuário).
 * A thread principal roda o menu de texto. Ela não altera o estado
 * diretamente: transforma cada comando num evento e o coloca na mesma
 * fila que os sensores usam, para o controlador atender.
 *
 * Threads do sistema:
 *   main (menu) ......... serviço / interface
 *   sensores ............ monitoramento, periódica   (sensores.c)
 *   controlador ......... atuação, reativa a eventos (controlador.c)
 *   logger .............. serviço, reativa          (logger.c)
 *
 * Só esta thread escreve na tela; as outras escrevem só no log.
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "controlador.h"
#include "estado.h"
#include "fila.h"
#include "logger.h"
#include "sensores.h"

#define OPCAO_VAZIA    -2 /* só Enter: redesenha o menu */
#define OPCAO_INVALIDA -1

static Fila g_eventos; /* sensores/menu -> controlador */

/* Ctrl+C só liga esta flag; o menu percebe e encerra com calma. */
static volatile sig_atomic_t g_sigint = 0;

static void tratar_sigint(int sinal) {
    (void)sinal;
    g_sigint = 1;
}

static void enviar_evento(TipoEvento tipo, Origem origem) {
    Mensagem m;
    memset(&m, 0, sizeof m);
    m.tipo = tipo;
    m.origem = origem;
    fila_inserir(&g_eventos, &m);
}

static void desenhar_menu(void) {
    EstadoVisao v;
    estado_ler(&v);
    printf("\n=== ESTACIONAMENTO ===\n");
    printf("Vagas livres: %d/%d | Cancela entrada: %s | Cancela saída: %s | Sensores: %s\n",
           v.vagas_livres, v.total_vagas,
           v.cancela_entrada ? "ABERTA" : "FECHADA",
           v.cancela_saida ? "ABERTA" : "FECHADA",
           v.sensores_ativos ? "ATIVOS" : "PAUSADOS");
    printf("1) Ver estado  2) Entrada manual  3) Saída manual  "
           "4) Pausar/retomar sensores  0) Sair\n> ");
    fflush(stdout);
}

/* Remove espaços e '\n' das pontas (altera 's'). */
static char *aparar(char *s) {
    while (*s == ' ' || *s == '\t')
        s++;
    char *fim = s + strlen(s);
    while (fim > s && (fim[-1] == ' ' || fim[-1] == '\t' || fim[-1] == '\n' || fim[-1] == '\r'))
        fim--;
    *fim = '\0';
    return s;
}

/* Validação da entrada: só aceita um número inteiro de 0 a 4, sem lixo. */
static int interpretar(const char *s) {
    if (*s == '\0')
        return OPCAO_VAZIA;
    char *endptr;
    long v = strtol(s, &endptr, 10);
    if (endptr == s || *endptr != '\0' || v < 0 || v > 4)
        return OPCAO_INVALIDA;
    return (int)v;
}

static void opcao_invalida(const char *texto) {
    printf("Opção inválida.\n");
    log_registrar("AVISO", "Opção inválida no menu: '%.20s'", texto);
}

/* Laço do menu. Retorna o motivo do encerramento (para o log). */
static const char *rodar_menu(void) {
    char linha[64];

    for (;;) {
        if (g_sigint)
            return "Ctrl+C";
        desenhar_menu();

        if (!fgets(linha, sizeof linha, stdin)) /* EOF, ou Ctrl+C (EINTR) */
            return g_sigint ? "Ctrl+C" : "fim da entrada";
        if (g_sigint)
            return "Ctrl+C";

        /* Linha maior que o buffer: descarta o resto e conta como inválida */
        if (!strchr(linha, '\n') && !feof(stdin)) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF)
                ;
            opcao_invalida(linha);
            continue;
        }

        char *texto = aparar(linha);
        switch (interpretar(texto)) {
        case OPCAO_VAZIA:
        case 1:
            break; /* só redesenha */
        case 2:
            enviar_evento(EVT_ENTRADA, ORIGEM_MANUAL);
            printf("Comando enviado.\n");
            break;
        case 3:
            enviar_evento(EVT_SAIDA, ORIGEM_MANUAL);
            printf("Comando enviado.\n");
            break;
        case 4:
            enviar_evento(EVT_ALTERNAR_SENSORES, ORIGEM_MANUAL);
            printf("Comando enviado.\n");
            break;
        case 0:
            return "opção 0";
        default:
            opcao_invalida(texto);
            break;
        }
    }
}

int main(int argc, char *argv[]) {
    const char *caminho_config = (argc > 1) ? argv[1] : "config.txt";
    pthread_t t_logger, t_controlador, t_sensores;
    Config cfg;

    /* 0. Bloqueia SIGINT: as threads criadas herdam a máscara, então
     *    só a main (que desbloqueia no passo 5) recebe o Ctrl+C. */
    sigset_t sinais;
    sigemptyset(&sinais);
    sigaddset(&sinais, SIGINT);
    pthread_sigmask(SIG_BLOCK, &sinais, NULL);

    /* 1. Log primeiro, para registrar até os problemas do config */
    if (log_iniciar("log.txt") != 0) {
        fprintf(stderr, "Erro: não foi possível abrir log.txt\n");
        return 1;
    }
    if (pthread_create(&t_logger, NULL, logger_thread, NULL) != 0) {
        fprintf(stderr, "Erro: não foi possível criar a thread logger\n");
        return 1;
    }

    /* 2. e 3. Marcador de execução, config e estado */
    log_registrar("INICIO", "=== Nova execução ===");
    config_carregar(caminho_config, &cfg);
    estado_iniciar(&cfg);
    fila_iniciar(&g_eventos);

    /* 4. Threads de trabalho */
    if (pthread_create(&t_controlador, NULL, controlador_thread, &g_eventos) != 0 ||
        pthread_create(&t_sensores, NULL, sensores_thread, &g_eventos) != 0) {
        fprintf(stderr, "Erro: não foi possível criar as threads\n");
        return 1;
    }

    /* 5. Ctrl+C: sem SA_RESTART, para o fgets do menu ser interrompido */
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = tratar_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    pthread_sigmask(SIG_UNBLOCK, &sinais, NULL);

    const char *motivo = rodar_menu();

    /* Encerramento, nesta ordem, para nenhum evento se perder */
    printf("\nEncerrando...\n");
    log_registrar("COMANDO", "Encerramento solicitado (%s)", motivo);

    /* 1) para os sensores (nenhum evento novo depois disso) */
    pthread_mutex_lock(&g_estado.mutex);
    g_estado.rodando = 0;
    pthread_cond_broadcast(&g_estado.cond_sensores);
    pthread_mutex_unlock(&g_estado.mutex);
    pthread_join(t_sensores, NULL);

    /* 2) controlador atende o que ainda está na fila (FIFO) e termina */
    enviar_evento(EVT_ENCERRAR, ORIGEM_SISTEMA);
    pthread_join(t_controlador, NULL);

    /* 3) logger grava tudo e termina */
    log_registrar("FIM", "Sistema encerrado");
    log_encerrar();
    pthread_join(t_logger, NULL);

    /* 4) libera recursos */
    log_finalizar();
    fila_destruir(&g_eventos);
    estado_destruir();

    printf("Encerrado.\n");
    return 0;
}
