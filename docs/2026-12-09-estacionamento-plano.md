# Mini SO de Estacionamento — Plano de Implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Simulador em C/pthreads de um estacionamento com sensores, controlador/cancelas, logger e menu, cumprindo o enunciado do trabalho de SO II.

**Architecture:** Um processo, 4 threads (`main`/menu, `sensores`, `controlador`, `logger`). Duas filas produtor-consumidor (buffer circular + mutex + 2 conds): eventos → controlador, linhas de log → logger. Estado global único protegido por mutex; só o controlador o altera.

**Tech Stack:** C11, POSIX threads, gcc 12 + make no WSL Debian. Testes: programas C com `assert` + um script bash de integração.

**Spec:** `docs/2026-12-09-estacionamento-design.md` (ler junto com este plano).

## Global Constraints

- Compilar com `gcc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -pthread`; **zero warnings**.
- Sem bibliotecas externas. Sem `scanf`. Sem espera ocupada.
- Comentários e mensagens em português. Cada `.c` começa com um comentário dizendo o papel do arquivo; os de thread dizem o tipo de tarefa do item 1.1 do PDF (monitoramento / atuação / serviço) e se é periódica ou reativa.
- Comandos rodam no WSL: `wsl -d Debian -- make -C /mnt/c/Codigos/FACU/SO <alvo>`.
- **`/mnt/c` ignora permissões Unix** (tudo aparece `rwxrwxrwx`). Todo teste que verifica `0600` grava em diretório do Linux (`/tmp` via `mktemp -d`).
- `valgrind` não está instalado; a checagem de corridas/vazamentos usa `-fsanitize=thread` e `-fsanitize=address,undefined`.
- O projeto não é repositório git: **não há passos de commit**.
- Formato de linha de log, verbatim: `[AAAA-MM-DD HH:MM:SS] [TIPO] mensagem`. Tipos: `INICIO`, `CONFIG`, `ENTRADA`, `NEGADO`, `SAIDA`, `CANCELA`, `ERRO`, `AVISO`, `COMANDO`, `FIM`.
- Config: `total_vagas` 1–1000 (padrão 10), `intervalo_sensor` 1–60 s (padrão 3), `sensores_ativos` 0/1 (padrão 1).

## Review Focus

1. `config.txt` salvo no Windows com finais de linha CRLF → valores lidos normalmente (o `\r` é aparado). Teste em Task 3.
2. Linha de config sem `=` ou com valor vazio (`total_vagas=`) → `AVISO`, mantém o padrão, não trava. Teste em Task 3.
3. `log.txt` não pode ser criado → mensagem em `stderr`, código de saída 1, sem travar. Teste em Task 6.
4. Segunda execução no mesmo diretório → log acumula, novo marcador `=== Nova execução ===`, permissão continua `0600`. Teste em Task 6.
5. Sensores ativos + comandos manuais ao mesmo tempo → vagas nunca ficam < 0 nem > total no log. Teste em Task 6.

---

### Task 1: Makefile, tipos de evento e fila produtor-consumidor

**Files:**
- Create: `Makefile`, `src/eventos.h`, `src/fila.h`, `src/fila.c`
- Test: `tests/test_fila.c`

**Interfaces:**
- Produces:
  - `eventos.h`: `TipoEvento` { `EVT_ENTRADA`, `EVT_SAIDA`, `EVT_ALTERNAR_SENSORES`, `EVT_ENCERRAR`, `EVT_LOG` }, `Origem` { `ORIGEM_SENSOR`, `ORIGEM_MANUAL`, `ORIGEM_SISTEMA` }, `typedef struct { TipoEvento tipo; Origem origem; char texto[256]; } Mensagem;`
  - `fila.h`: `#define FILA_CAPACIDADE 32`; `typedef struct { Mensagem itens[FILA_CAPACIDADE]; int inicio, fim, qtd; pthread_mutex_t mutex; pthread_cond_t nao_vazia, nao_cheia; } Fila;`
  - `void fila_iniciar(Fila *f); void fila_destruir(Fila *f); void fila_inserir(Fila *f, const Mensagem *m); void fila_remover(Fila *f, Mensagem *m);` (inserir bloqueia se cheia, remover bloqueia se vazia)
  - Makefile: alvos `all` (gera `estacionamento` a partir de `src/*.c`, só quando `src/main.c` existir), `test` (compila cada `tests/test_*.c` para `build/` ligando todos os objetos de `src/` exceto `main.o` e roda um por um, parando no primeiro que falhar), `clean`. Variável `EXTRA ?=` acrescentada a CFLAGS e LDFLAGS (usada pelos sanitizers na Task 7). Objetos em `build/`.

- [ ] **Step 1: Escrever `tests/test_fila.c`**
  - `teste_ordem_fifo`: insere 3 mensagens com `texto` "a", "b", "c"; remove 3 → assert ordem "a","b","c" e `qtd == 0`.
  - `teste_produtor_consumidor`: 2 threads produtoras inserem 1000 mensagens cada (`origem` = id do produtor, `texto` = número sequencial 0..999); a `main` remove 2000. Assert: 1000 de cada origem e, por origem, números estritamente crescentes (nada perdido, nada duplicado, ordem preservada — e como 2000 > 32, os produtores bloquearam em `nao_cheia`).
  - `main` chama os dois e imprime `test_fila: OK`.
- [ ] **Step 2:** Rodar `make test` → falha de compilação (`fila.h` não existe).
- [ ] **Step 3:** Criar `eventos.h`, `fila.h`, `fila.c` e `Makefile` conforme Interfaces. `while` (não `if`) em volta de cada `pthread_cond_wait`; `inserir` sinaliza `nao_vazia`, `remover` sinaliza `nao_cheia`. Comentar em `fila.c` qual problema cada mecanismo evita (spec §6.2).
- [ ] **Step 4:** Rodar `make test` → `test_fila: OK`, sem warnings.

---

### Task 2: Logger (thread de serviço)

**Files:**
- Create: `src/logger.h`, `src/logger.c`, `tests/util_teste.h`
- Test: `tests/test_logger.c`

**Interfaces:**
- Consumes: `Fila`, `fila_*`, `Mensagem`, `EVT_LOG`, `EVT_ENCERRAR` (Task 1).
- Produces (`logger.h`):
  - `int log_iniciar(const char *caminho);` — inicia a fila de log interna (static em `logger.c`), abre com `open(O_WRONLY|O_CREAT|O_APPEND, 0600)` + `fchmod(fd, 0600)` + `fdopen`. Retorna 0 ou -1 (sem abortar; quem decide é o `main`).
  - `void *logger_thread(void *arg);` — `arg` ignorado. Laço `fila_remover` → `fputs` + `fflush`; sai em `EVT_ENCERRAR`.
  - `void log_registrar(const char *tipo, const char *fmt, ...) __attribute__((format(printf, 2, 3)));` — formata a linha completa (`localtime_r`, `strftime("%Y-%m-%d %H:%M:%S")`, `vsnprintf`, termina com `\n`) e insere como `EVT_LOG`.
  - `void log_encerrar(void);` — insere `EVT_ENCERRAR` na fila de log.
  - `void log_finalizar(void);` — depois do join: `fclose` e `fila_destruir`.
  - `tests/util_teste.h` (só `static` functions): `char *ler_arquivo(const char *caminho)` (malloc, caller libera; NULL se não existe), `int contar(const char *texto, const char *sub)`, `void log_teste_iniciar(const char *caminho, pthread_t *t)` (remove o arquivo, `log_iniciar` com assert == 0, cria `logger_thread`), `char *log_teste_encerrar(const char *caminho, pthread_t t)` (`log_encerrar`, join, `log_finalizar`, retorna `ler_arquivo`).

- [ ] **Step 1: Escrever `tests/test_logger.c`** (caminhos em `/tmp/test_estac_log.txt`)
  - `teste_formato`: `log_registrar("ENTRADA", "Carro #%d liberado", 7)` e `log_registrar("AVISO", "x")`. Assert: 2 linhas; a primeira dá 8 campos em `sscanf(l, "[%4d-%2d-%2d %2d:%2d:%2d] [%15[^]]] %255[^\n]", ...)` com tipo `"ENTRADA"` e mensagem `"Carro #7 liberado"`.
  - `teste_permissao_e_append`: cria o arquivo antes com conteúdo `"antigo\n"` e `chmod 0644`; `log_iniciar`; registra 1 linha; encerra. Assert: `stat` → `(st_mode & 0777) == 0600`; conteúdo começa com `"antigo\n"` e tem 2 linhas.
  - `teste_falha_abrir`: `log_iniciar("/diretorio_inexistente/x.txt") == -1`.
- [ ] **Step 2:** `make test` → falha de compilação (`logger.h`).
- [ ] **Step 3:** Implementar `logger.c`/`logger.h` e `util_teste.h` conforme Interfaces.
- [ ] **Step 4:** `make test` → `test_fila: OK`, `test_logger: OK`.

---

### Task 3: Leitura e validação do config

**Files:**
- Create: `src/config.h`, `src/config.c`
- Test: `tests/test_config.c`

**Interfaces:**
- Consumes: `log_registrar` (Task 2); `util_teste.h`.
- Produces (`config.h`):
  - `#define CONFIG_PADRAO_VAGAS 10`, `CONFIG_PADRAO_INTERVALO 3`, `CONFIG_PADRAO_SENSORES 1`
  - `typedef struct { int total_vagas; int intervalo_sensor; int sensores_ativos; } Config;`
  - `void config_carregar(const char *caminho, Config *cfg);` — sempre preenche `cfg` (padrões primeiro). Regras: spec §6.4. Apara espaços **e `\r`** nas pontas de chave e valor. Valor convertido com `strtol` + checagem de `endptr` (tem que consumir tudo) + faixa. Mensagens: arquivo inexistente → `ERRO`; valor inválido, chave desconhecida, linha sem `=` → `AVISO` citando a chave/linha; no fim, sempre `CONFIG "total_vagas=%d intervalo_sensor=%d sensores_ativos=%d"`.

- [ ] **Step 1: Escrever `tests/test_config.c`** (cada teste grava um config em `/tmp`, abre o log de teste, chama `config_carregar`, fecha o log e confere)
  - `teste_valido`: `"# comentario\n\n  total_vagas = 5 \nintervalo_sensor=2\nsensores_ativos=0\n"` → `{5, 2, 0}`; log com 0 `[AVISO]` e 1 `[CONFIG]` contendo `"total_vagas=5"`.
  - `teste_crlf`: `"total_vagas=7\r\nintervalo_sensor=4\r\nsensores_ativos=1\r\n"` → `{7, 4, 1}`, 0 `[AVISO]`.
  - `teste_invalidos`: `"total_vagas=-5\nintervalo_sensor=abc\nsensores_ativos=2\n"` → `{10, 3, 1}`; 3 `[AVISO]`.
  - `teste_limites`: `total_vagas=1000` → 1000; em outro arquivo `total_vagas=1001` → 10; `total_vagas=5x` → 10; `intervalo_sensor=60` → 60; `intervalo_sensor=0` → 3.
  - `teste_linhas_estranhas`: `"cor=azul\nlinha sem igual\ntotal_vagas=\n"` → padrões; 3 `[AVISO]`; log contém `"cor"`.
  - `teste_arquivo_inexistente`: `config_carregar("/tmp/nao_existe_estac.txt", &c)` → padrões; 1 `[ERRO]`; 1 `[CONFIG]`.
- [ ] **Step 2:** `make test` → falha de compilação (`config.h`).
- [ ] **Step 3:** Implementar `config.c` com `fgets` linha a linha (buffer 256) e uma função `static int converter_int(const char *s, int min, int max, int *saida)`.
- [ ] **Step 4:** `make test` → todos OK.

---

### Task 4: Estado global e controlador (tarefa de atuação, reativa)

**Files:**
- Create: `src/estado.h`, `src/estado.c`, `src/controlador.h`, `src/controlador.c`
- Test: `tests/test_controlador.c`

**Interfaces:**
- Consumes: `Fila`/`fila_*`, `Mensagem`, tipos de evento (Task 1); `log_registrar` (Task 2); `Config` (Task 3).
- Produces:
  - `estado.h`: `typedef struct { int total_vagas, vagas_livres, cancela_entrada, cancela_saida, sensores_ativos, rodando, proximo_carro, intervalo_sensor; pthread_mutex_t mutex; pthread_cond_t cond_sensores; } Estado;` — `extern Estado g_estado;`
  - `typedef struct { int total_vagas, vagas_livres, cancela_entrada, cancela_saida, sensores_ativos; } EstadoVisao;`
  - `void estado_iniciar(const Config *cfg);` (vagas_livres = total, cancelas 0, rodando 1, proximo_carro 1) `void estado_destruir(void); void estado_ler(EstadoVisao *v);` (cópia sob mutex)
  - `controlador.h`: `extern int g_tempo_cancela_ms;` (definido em `controlador.c` = 1000; testes baixam para 10) e `void *controlador_thread(void *arg);` — `arg` é `Fila *` de eventos. Comportamento: spec §6.7, incluindo `static void acionar_cancela(int *cancela, const char *nome)` com a pausa via `nanosleep` **fora** do mutex e logs feitos com o mutex solto. Origem aparece na mensagem como `"sensor"` ou `"manual"`.

- [ ] **Step 1: Escrever `tests/test_controlador.c`**
  - Setup: log de teste, `Config c = {2, 1, 0}`, `estado_iniciar(&c)`, `g_tempo_cancela_ms = 10`, `Fila ev`, thread `controlador_thread(&ev)`.
  - Inserir, nesta ordem: ENTRADA(sensor), ENTRADA(manual), ENTRADA(sensor), SAIDA, SAIDA, SAIDA, ALTERNAR_SENSORES, ENCERRAR; join.
  - Assert em `estado_ler`: `vagas_livres == 2`, `sensores_ativos == 1`, `cancela_entrada == 0`, `cancela_saida == 0`.
  - Assert no log: `[ENTRADA]` 2×, `[NEGADO]` 1×, `[SAIDA]` 2×, `[ERRO]` 1×, `[CANCELA]` 8×, `[COMANDO]` 1×; contém `"Carro #1"`, `"Carro #2"`, `"manual"`, `"LOTADO"`; `"Carro #3"` aparece 0×.
- [ ] **Step 2:** `make test` → falha de compilação.
- [ ] **Step 3:** Implementar `estado.c` e `controlador.c` conforme Interfaces e spec §6.3/§6.7.
- [ ] **Step 4:** `make test` → todos OK.

---

### Task 5: Sensores (tarefa de monitoramento, periódica)

**Files:**
- Create: `src/sensores.h`, `src/sensores.c`
- Test: `tests/test_sensores.c`

**Interfaces:**
- Consumes: `g_estado` (Task 4), `Fila`/`fila_inserir` (Task 1), `log_registrar` (Task 2).
- Produces: `void *sensores_thread(void *arg);` — `arg` é `Fila *` de eventos. Laço exatamente como spec §6.6: espera com `pthread_cond_wait` quando pausado, `pthread_cond_timedwait` (CLOCK_REALTIME, `agora + intervalo_sensor`) quando ativo; só gera evento quando o `timedwait` retorna `ETIMEDOUT` e ainda está `rodando && sensores_ativos`. Vazio (`vagas_livres == total_vagas`) → ENTRADA; senão 50/50 com `rand_r` (semente `time(NULL) ^ pthread_self` local). Evento inserido com o mutex do estado **solto**.

- [ ] **Step 1: Escrever `tests/test_sensores.c`**
  - Setup: log de teste, `Config c = {3, 1, 1}`, `estado_iniciar`, `Fila ev`, thread `sensores_thread(&ev)`.
  - `periodicidade`: esperar 2,5 s (`nanosleep`) → `2 <= ev.qtd <= 3` (ler sob `ev.mutex`); o primeiro removido é `EVT_ENTRADA` com `ORIGEM_SENSOR`. Esvaziar a fila.
  - `pausa`: sob `g_estado.mutex`, `sensores_ativos = 0` + `pthread_cond_signal`; esperar 2,2 s → `ev.qtd == 0`.
  - `encerramento_rapido`: sob mutex, `rodando = 0` + `pthread_cond_broadcast`; medir o `pthread_join` com `clock_gettime(CLOCK_MONOTONIC)` → menos de 0,5 s.
- [ ] **Step 2:** `make test` → falha de compilação.
- [ ] **Step 3:** Implementar `sensores.c`.
- [ ] **Step 4:** `make test` → todos OK (este teste leva ~5 s).

---

### Task 6: `main` — inicialização, menu, encerramento, Ctrl+C

**Files:**
- Create: `src/main.c`, `tests/integracao.sh`
- Modify: `Makefile` (alvo `integracao`: depende de `estacionamento`, roda `bash tests/integracao.sh ./estacionamento`)

**Interfaces:**
- Consumes: tudo das Tasks 1–5.
- Produces: executável `./estacionamento [arquivo_config]` (padrão `config.txt`), log sempre `log.txt` no diretório atual. Ordem de inicialização e de encerramento **exatamente** como spec §6.8 (passos 0–5 e 1–5). Falha em `log_iniciar` → `fprintf(stderr, "Erro: não foi possível abrir log.txt\n")`, retorna 1. Menu redesenhado a cada volta no formato do spec §6.8. Regras de entrada: espaços nas pontas permitidos; linha vazia/`1` → redesenha; `2`/`3`/`4` → evento `ORIGEM_MANUAL` + "Comando enviado."; fora de 0–4, texto ou lixo após o número → "Opção inválida." + `AVISO "Opção inválida no menu: '%.20s'"`; linha maior que o buffer → descarta até `\n`, conta como **uma** opção inválida; `0`/EOF/`g_sigint` → encerramento. Ao final imprime `Encerrado.` e retorna 0.

- [ ] **Step 1: Escrever `tests/integracao.sh`** (`set -u`; cada cenário em `mktemp -d` dentro de `/tmp`; binário recebido em `$1`, convertido para caminho absoluto; função `falha` que imprime o cenário e sai com 1; no fim `integracao: OK`)
  1. **fluxo**: config `total_vagas=3`, `intervalo_sensor=60`, `sensores_ativos=0`; stdin `printf '2\n2\n2\n2\nabc\n9\n\n3\n0\n'`. Esperado: saída 0; stdout contém `Opção inválida.` e `Encerrado.`; log com `[ENTRADA]` 3×, `[NEGADO]` 1×, `[SAIDA]` 1×, `[AVISO]` 2×, `[FIM]` 1×, `=== Nova execução ===` 1×; `stat -c %a log.txt` = `600`.
  2. **segunda execução** (mesmo diretório do cenário 1, stdin `0\n`): `=== Nova execução ===` 2×, `[FIM]` 2×, permissão `600`.
  3. **config inexistente**: `./estacionamento nao_existe.txt` com stdin `0\n` → saída 0; log com `[ERRO]` e `total_vagas=10`.
  4. **EOF**: stdin vazio (`< /dev/null`) → saída 0, `[FIM]` no log.
  5. **linha longa**: 200 `x` + `\n0\n` → saída 0; `[AVISO]` 1×.
  6. **Ctrl+C**: `mkfifo in; (sleep 10 > in) &`, programa com `< in` em background, `sleep 1`, `kill -INT $pid`, `wait $pid` → saída 0 em menos de 3 s; `[FIM]` no log.
  7. **log impossível**: `mkdir log.txt` antes de rodar → saída 1; stderr contém `log.txt`.
  8. **concorrência**: config `total_vagas=2`, `intervalo_sensor=1`, `sensores_ativos=1`; stdin = `(for i in $(seq 8); do echo 2; sleep 0.5; echo 3; sleep 0.5; done; echo 0)`. Esperado: saída 0; em toda linha de log com padrão `vagas livres X/2`, `0 <= X <= 2` (extrair com `grep -o 'vagas livres [0-9-]*/2'`). Linhas `[ERRO]` são permitidas aqui (saída manual com estacionamento vazio é um caso válido).
- [ ] **Step 2:** `make integracao` → falha (`main.c` não existe).
- [ ] **Step 3:** Implementar `main.c` conforme Interfaces e spec §6.8 (incluindo a verificação de `g_sigint` no topo do laço e logo após o `fgets`).
- [ ] **Step 4:** `make integracao` → `integracao: OK`; `make test` continua OK; `make` sem warnings.

---

### Task 7: Arquivos de entrega e checagem com sanitizers

**Files:**
- Create: `config.txt` (padrões: 10 / 3 / 1, com comentários explicando cada chave), `config_demo.txt` (3 / 3 / 1), `README.md`, `log.txt` de exemplo
- Modify: `Makefile` (alvo `sanitize`: `make clean && make test integracao EXTRA=-fsanitize=thread` e depois o mesmo com `EXTRA="-fsanitize=address,undefined"`)

**Interfaces:**
- Consumes: executável e alvos das Tasks 1–6.

- [ ] **Step 1:** `make sanitize` → nenhum relatório `WARNING: ThreadSanitizer`, `ERROR: AddressSanitizer` ou `runtime error`; todos os testes OK. Corrigir o que aparecer (se a biblioteca do sanitizer não estiver instalada, registrar isso no README e seguir).
- [ ] **Step 2:** Escrever `README.md`: requisitos; `make`, `make test`, `make integracao`; como executar (`./estacionamento [config]`); opções do menu; formato do config; **aviso de que em WSL a permissão `0600` só aparece fora de `/mnt/c`** (copiar a pasta para `~`); roteiro da demonstração (spec §9); tabela tarefa → arquivo → tipo (spec §4).
- [ ] **Step 3:** Gerar o `log.txt` de exemplo numa execução real de ~30 s com `config_demo.txt` cobrindo: entradas por sensor, pausa, entradas manuais até `NEGADO`, opção inválida, saída e encerramento pela opção 0. Copiar o resultado para a raiz do projeto.
- [ ] **Step 4:** `make clean && make && make test && make integracao` → tudo OK, zero warnings.
