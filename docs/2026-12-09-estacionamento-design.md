# Mini SO de Controle de Estacionamento — Design

Data: 2026-12-09 · Apresentação: sexta-feira, 2026-12-11

## 1. Intenção

Trabalho final de Sistemas Operacionais II (enunciado: `Trabalho_Final_SO2_Revisado.pdf`).
Um simulador em C, em espaço de usuário no Linux, que controla um estacionamento.

O que importa para o grupo:
- cumprir **tudo** que o PDF pede, **sem funcionalidades extras** (não vamos atrás do 0,5 extra);
- código **simples e organizado**: cada integrante precisa entender o fluxo completo e
  conseguir apontar no código onde está cada mecanismo (thread, mutex, variável de condição,
  fila, config, log, validação);
- ficar pronto e testado até sexta (2 dias).

**Anti-objetivos** (seria um fracasso mesmo funcionando): código "esperto" difícil de explicar,
mecanismos que ninguém do grupo sabe justificar, espera ocupada, saída bagunçada na tela.

**Fora do escopo:** sensor por vaga, prioridades, interface com atualização automática (ncurses),
múltiplos processos, autenticação/usuários, relatório escrito (será feito depois, a partir deste design).

## 2. Restrições

- C (C11) + pthreads, compilado com `gcc -Wall -Wextra -pthread`. Deve compilar **sem warnings**.
- Ambiente de desenvolvimento e teste: WSL Debian (gcc 12.2, make 4.3), que é o ambiente Linux
  equivalente aceito pelo PDF.
- Sem bibliotecas externas.
- Entregáveis de código: fontes `.c`/`.h` comentados, `Makefile`, `README.md`,
  `config.txt`, um `log.txt` gerado em execução de teste.

## 3. Abordagens consideradas

| Abordagem | Trade-off | Decisão |
|---|---|---|
| **A) Um processo, várias threads (pthreads)** | Menos código, estado compartilhado direto protegido por mutex, fácil de depurar e de explicar | **Escolhida** |
| B) Vários processos (fork) + pipes | Mostra "processo" literal, mas o contador de vagas exigiria memória compartilhada; mais pontos de falha | Descartada |
| C) Threads + logger como processo filho via pipe | Um exemplo extra de IPC, ~40 linhas a mais e cuidado no encerramento do filho | Descartada (só se o professor exigir processo) |

Sensoriamento: **sensores nas cancelas (entrada e saída) + contador de vagas**, não um sensor por
vaga. Por vaga exigiria vetor de vagas e escolha de vaga sem ganhar nenhum critério.

## 4. Arquitetura

```
 [sensores]  periódica: a cada intervalo_sensor seg sorteia ENTRADA ou SAIDA
      │
      ▼
  fila_eventos  (buffer circular + mutex + cond nao_vazia/nao_cheia)
      ▲                              │
 [main / menu]  comandos manuais     ▼
                              [controlador]  reativo + atuação: bloqueia na fila, aplica a regra,
                                             abre/fecha as cancelas, único que altera o estado
                                     │
                                     ▼
                                fila_log ──► [logger]  grava log.txt com data/hora
```

4 threads no total: `main` (menu), `sensores`, `controlador`, `logger`.

Mapeamento para o item 1.1 do PDF (vai em comentário no topo de cada `.c`):

| Tipo exigido | Thread | Periódica / reativa |
|---|---|---|
| Monitoramento | `sensores` | periódica |
| Atuação | `controlador` (decide e aciona as cancelas) | reativa a eventos |
| Serviço | `logger` (registro) e `main` (interface) | reativa |

### Princípios que simplificam a explicação
1. **Só o controlador altera o estado** (vagas, cancelas, flag dos sensores). Os outros só leem (sob mutex).
2. **Só o menu escreve na tela.** As threads escrevem apenas no log (via `fila_log`).
   O comportamento em tempo real é visto com `tail -f log.txt` em outro terminal.
3. **Uma única implementação de fila** (`fila.c`) usada para os dois canais.
4. **Nenhuma espera ocupada.** Esperas por eventos são `pthread_cond_wait`/`pthread_cond_timedwait`.
   A única pausa fixa é o tempo da cancela aberta (1 s, `nanosleep`), que simula o carro passando.

## 5. Arquivos

```
SO/
├── Makefile           # make / make run / make clean
├── README.md          # compilar, executar, roteiro de teste
├── config.txt         # configuração padrão
├── config_demo.txt    # 3 vagas, intervalo 3s (para a apresentação)
├── docs/
└── src/
    ├── main.c         # inicialização, menu, encerramento
    ├── config.c/.h    # leitura e validação do config
    ├── estado.c/.h    # struct Estado + mutex + cond dos sensores
    ├── fila.c/.h      # fila produtor-consumidor (buffer circular)
    ├── eventos.h      # tipos de evento / struct Mensagem
    ├── sensores.c/.h  # thread periódica
    ├── controlador.c/.h # thread reativa
    └── logger.c/.h    # thread de log + função log_registrar()
```

O executável se chama `estacionamento` e recebe opcionalmente o caminho do config:
`./estacionamento [arquivo_config]` (padrão `config.txt`). O log é sempre `log.txt` no diretório atual.

## 6. Componentes

### 6.1 `eventos.h`
```c
typedef enum {
    EVT_ENTRADA,            /* carro chegou na cancela de entrada */
    EVT_SAIDA,              /* carro passou na cancela de saída   */
    EVT_ALTERNAR_SENSORES,  /* comando do menu: pausar/retomar     */
    EVT_ENCERRAR,           /* sinaliza fim para o consumidor      */
    EVT_LOG                 /* item da fila de log (usa texto)     */
} TipoEvento;

typedef enum { ORIGEM_SENSOR, ORIGEM_MANUAL, ORIGEM_SISTEMA } Origem;

typedef struct {
    TipoEvento tipo;
    Origem     origem;
    char       texto[256];  /* usado só na fila de log: linha já formatada */
} Mensagem;
```

### 6.2 `fila.c/.h`: produtor-consumidor
- Buffer circular de capacidade fixa (`FILA_CAPACIDADE 32`) de `Mensagem`.
- `pthread_mutex_t mutex`, `pthread_cond_t nao_vazia`, `pthread_cond_t nao_cheia`.
- API: `fila_iniciar`, `fila_destruir`, `fila_inserir` (bloqueia se cheia), `fila_remover` (bloqueia se vazia).
- Usar `while` (não `if`) em volta de `pthread_cond_wait`, por causa de despertares espúrios.
- **Problemas que evita:** condição de corrida em `inicio/fim/qtd` (mutex), perda ou sobrescrita
  de eventos (`nao_cheia`), espera ocupada do consumidor (`nao_vazia`).

### 6.3 `estado.c/.h`
```c
typedef struct {
    int total_vagas;
    int vagas_livres;
    int cancela_entrada;   /* 0 = FECHADA, 1 = ABERTA */
    int cancela_saida;     /* 0 = FECHADA, 1 = ABERTA */
    int sensores_ativos;   /* 1 = gerando eventos, 0 = pausado */
    int rodando;           /* 0 = encerramento solicitado     */
    int proximo_carro;     /* id sequencial atribuído na entrada */
    pthread_mutex_t mutex;
    pthread_cond_t  cond_sensores; /* acorda sensores ao retomar/encerrar */
} Estado;
```
Instância global única `g_estado` (declarada `extern` no `.h`). Funções pequenas, como
`estado_ler(&copia)`, que copia o struct sob mutex para o menu exibir.
**Problema que evita:** o menu ler um contador pela metade enquanto o controlador o altera, e
estado inconsistente (ex.: vagas negativas).

### 6.4 `config.c/.h`
- Formato `chave=valor`, uma por linha; linhas vazias e iniciadas por `#` ignoradas; espaços
  em volta são aparados.
- Parâmetros:

  | chave | faixa válida | padrão |
  |---|---|---|
  | `total_vagas` | 1–1000 | 10 |
  | `intervalo_sensor` (segundos) | 1–60 | 3 |
  | `sensores_ativos` | 0 ou 1 | 1 |

- Conversão com `strtol` verificando `endptr` e faixa. Valor inválido → usa padrão + `AVISO` no log.
  Chave desconhecida → `AVISO`. Arquivo inexistente → todos os padrões + `ERRO` no log, programa continua.
- No fim, registra no log os valores efetivamente usados (`CONFIG`).

### 6.5 `logger.c/.h`
- `log_iniciar(caminho)`: `open(caminho, O_WRONLY|O_CREAT|O_APPEND, 0600)` + `fchmod(fd, 0600)`
  (garante a permissão mesmo se o arquivo já existia) + `fdopen`. Falha em abrir o log → mensagem
  em `stderr` e o programa termina com código 1 (único erro fatal).
- `log_registrar(const char *tipo, const char *fmt, ...)`: chamada por qualquer thread; monta
  `"[AAAA-MM-DD HH:MM:SS] [TIPO] mensagem"` (`localtime_r` + `strftime` + `vsnprintf`) e insere
  em `fila_log`.
- Thread logger: laço `fila_remover` → `fputs` + `fflush` (para o `tail -f` ver na hora).
  Termina ao receber `EVT_ENCERRAR`, depois de gravar tudo que veio antes (FIFO).
- Tipos usados: `INICIO`, `CONFIG`, `ENTRADA`, `NEGADO`, `SAIDA`, `CANCELA`, `ERRO`, `AVISO`, `COMANDO`, `FIM`.

### 6.6 `sensores.c/.h`: tarefa periódica
Laço, com o mutex de `g_estado`:
- enquanto `rodando && !sensores_ativos` → `pthread_cond_wait(cond_sensores)` (pausado, sem gastar CPU);
- se `!rodando` → sai;
- senão `pthread_cond_timedwait(cond_sensores, agora + intervalo_sensor)`. Isso é a pausa periódica,
  mas acorda na hora se o programa for encerrado ou pausado;
- se expirou o tempo, ainda está rodando e ativo: lê se há carros estacionados, solta o mutex e
  sorteia (`rand_r` com semente local). Se o estacionamento está vazio gera `EVT_ENTRADA`;
  senão 50 % `EVT_ENTRADA` / 50 % `EVT_SAIDA`. Insere em `fila_eventos` com `ORIGEM_SENSOR`.
  (Entradas com o estacionamento cheio acontecem naturalmente e viram `NEGADO`.)

### 6.7 `controlador.c/.h`: tarefa reativa e de atuação
Laço `fila_remover(fila_eventos)` (bloqueante). Para cada evento, com o mutex do estado:
- `EVT_ENTRADA`: se `vagas_livres > 0` → decrementa, atribui `id = proximo_carro++`,
  log `ENTRADA "Carro #id liberado (sensor|manual) - vagas livres X/N"` e **aciona a cancela de entrada**;
  senão log `NEGADO "Carro barrado na entrada: estacionamento LOTADO (N/N)"` (cancela não abre).
- `EVT_SAIDA`: se `vagas_livres < total_vagas` → incrementa, log `SAIDA "Carro saiu - vagas livres X/N"`
  e **aciona a cancela de saída**;
  senão log `ERRO "Saída registrada com estacionamento vazio - ignorada"`.
- **Acionar cancela** (função `acionar_cancela(int *cancela, const char *nome)`):
  com mutex → `*cancela = 1`; log `CANCELA "Cancela de entrada|saída ABERTA"`; sem mutex →
  `nanosleep` de `TEMPO_CANCELA_MS` (1000, constante em `controlador.c`) simulando o carro passando;
  com mutex → `*cancela = 0`; log `CANCELA "... FECHADA"`. A pausa é feita **sem** o mutex, para o
  menu continuar lendo o estado (e mostrar ABERTA se redesenhado nesse momento). Eventos que chegam
  durante a pausa esperam na fila, como carros na fila da cancela.
- `EVT_ALTERNAR_SENSORES`: inverte `sensores_ativos`, `pthread_cond_signal(cond_sensores)`,
  log `COMANDO "Sensores pausados|retomados"`.
- `EVT_ENCERRAR`: sai do laço.
O log é chamado depois de soltar o mutex do estado (usando valores copiados), para não segurar
dois mutexes ao mesmo tempo.

### 6.8 `main.c`: inicialização, menu, encerramento
**Inicialização (ordem importa):**
0. Bloquear `SIGINT` com `pthread_sigmask`. Toda thread criada a partir daqui herda a máscara
   e nunca recebe o sinal; só a `main` vai tratá-lo.
1. `fila_iniciar` das duas filas; `log_iniciar("log.txt")`; criar thread logger.
2. `log_registrar("INICIO", "=== Nova execução ===")`.
3. Ler config (os avisos já vão para o log); preencher `g_estado`.
4. Criar as threads `controlador` e `sensores`.
5. Instalar `sigaction(SIGINT)` **sem** `SA_RESTART` (o handler só faz `g_sigint = 1`,
   `volatile sig_atomic_t`) e desbloquear `SIGINT` na `main`. Assim o Ctrl+C interrompe o
   `fgets` do menu, que retorna `NULL`.

**Menu:**
```
=== ESTACIONAMENTO ===
Vagas livres: 1/3 | Cancela entrada: FECHADA | Cancela saída: FECHADA | Sensores: ATIVOS
1) Ver estado  2) Entrada manual  3) Saída manual  4) Pausar/retomar sensores  0) Sair
>
```
- Lê linha com `fgets` (buffer 64). Linha vazia ou `1` → só redesenha.
- Converte com `strtol`; qualquer coisa fora de `0–4` (texto, número inválido, lixo após o número)
  → "Opção inválida" na tela + `AVISO` no log com o texto digitado (truncado).
- `2`/`3`/`4` → insere evento em `fila_eventos` com `ORIGEM_MANUAL` e mostra "Comando enviado".
  O resultado (liberado/negado) aparece no log e no próximo redesenho.
- `0`, `EOF` (Ctrl+D) ou `fgets` retornando `NULL` por `SIGINT` (Ctrl+C) → encerramento.
- `g_sigint` é verificado no topo do laço do menu **e** logo após o `fgets` (antes de usar a linha,
  que pode vir parcial se interrompida). *(Decisão do builder-check: se o Ctrl+C chegar fora do
  `fgets`, ele é atendido na próxima volta do laço; a janela mínima restante entre a checagem e o
  `fgets` é aceita para não introduzir `sigwait`/`pselect`.)*
- Linha maior que o buffer: descartar o resto até `\n` e tratar como opção inválida.

**Encerramento (ordem garante que nenhum evento se perde):**
1. `log COMANDO "Encerramento solicitado"`.
2. Com mutex: `rodando = 0`; `pthread_cond_broadcast(cond_sensores)`. `pthread_join(sensores)`.
3. Inserir `EVT_ENCERRAR` em `fila_eventos`; `pthread_join(controlador)`. Ele processa os eventos
   pendentes antes, por ser FIFO.
4. `log FIM "Sistema encerrado"`; inserir `EVT_ENCERRAR` em `fila_log`; `pthread_join(logger)`.
5. Fechar o arquivo, destruir filas, mutex e conds. Imprimir "Encerrado." e retornar 0.

## 7. Política de atendimento de eventos (item 1.2 do PDF)
**FIFO**: eventos de sensores e comandos manuais compartilham uma fila e são atendidos na ordem
de chegada por uma única thread consumidora. Justificativa: num estacionamento a ordem de
chegada à cancela é a regra justa, e um único consumidor serializa as decisões sobre as vagas.

## 8. Segurança e robustez (item 4 do PDF)
- Validação de toda entrada do menu (sem `scanf`, sem estouro de buffer).
- Validação do config com faixa e padrão seguro.
- `log.txt` com permissão `0600` (só o dono lê/escreve).
- Regras de negócio impedem estado impossível (vagas < 0 ou > total).
- Retornos de `pthread_create`, `open`, `fopen` verificados.

## 9. Demonstração (5–8 min)
Dois terminais: `./estacionamento config_demo.txt` e `tail -f log.txt`.
1. Mostrar `config_demo.txt`.
2. Rodar: sensores geram carros, log anda no outro terminal.
3. Pausar sensores (4), fazer entradas manuais (2) até lotar → `NEGADO`.
4. Digitar `abc` / `9` → opção inválida no log.
5. Config com `total_vagas=-5` → padrão usado + `AVISO`.
6. Opção 0 → encerramento limpo; `ls -l log.txt` → `-rw-------`.
7. Cada integrante mostra no código o arquivo que domina.

## 10. Testes (feitos pelo builder antes de entregar)
- `make` sem warnings.
- Execução scriptada via stdin (ex.: `printf '4\n2\n2\n2\n2\nabc\n0\n' | ./estacionamento config_demo.txt`)
  com verificação do `log.txt` (liberado 3×, NEGADO 1×, AVISO, FIM).
- Config inexistente, config com valores inválidos.
- Ctrl+C durante o menu encerra limpo (linha `FIM` no log).
- Rodar com `valgrind --leak-check=full` (se disponível) ou `-fsanitize=thread` uma vez para checar
  corridas/vazamentos.

## 11. Deixado para o builder
- Nomes exatos de funções auxiliares e organização interna de cada `.c`.
- Texto exato das mensagens (mantendo os tipos de log acima).
- Conteúdo do README (compilar, executar, roteiro de teste e da demo).
- Gerar o `log.txt` de exemplo para entrega a partir de uma execução real.
