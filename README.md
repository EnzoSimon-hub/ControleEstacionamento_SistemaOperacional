# Mini SO de Controle de Estacionamento

Trabalho final de Sistemas Operacionais II. Simulador em C, em espaço de usuário no Linux,
que controla um estacionamento: sensores nas cancelas detectam carros, um controlador
libera ou nega a entrada conforme as vagas, as cancelas abrem e fecham, e tudo é
registrado em `log.txt`.

## Requisitos

- Linux (ou WSL) com `gcc` e `make`
- Nenhuma biblioteca externa (só pthreads)

## Compilar e testar

```bash
make              # gera ./estacionamento
make test         # testes de unidade (fila, logger, config, controlador, sensores)
make integracao   # roda o programa inteiro em 8 cenários (fluxo, Ctrl+C, config inválido...)
make sanitize     # todos os testes com -fsanitize=thread e -fsanitize=address,undefined
make clean
```

## Executar

```bash
./estacionamento                    # usa config.txt
./estacionamento config_demo.txt    # 3 vagas, sensores começam pausados (apresentação)
```

Em outro terminal, acompanhe o que as threads fazem em tempo real:

```bash
tail -f log.txt
```

> **WSL:** em `/mnt/c/...` o Linux não guarda permissões, e o `log.txt` aparece como
> `rwxrwxrwx`. Para ver a permissão `0600` funcionando, copie a pasta para o Linux:
> `cp -r /mnt/c/Codigos/FACU/SO ~/estacionamento && cd ~/estacionamento && make`.

### Menu

```
=== ESTACIONAMENTO ===
Vagas livres: 1/3 | Cancela entrada: FECHADA | Cancela saída: FECHADA | Sensores: ATIVOS
1) Ver estado  2) Entrada manual  3) Saída manual  4) Pausar/retomar sensores  0) Sair
>
```

| Opção | Ação |
|---|---|
| 1 ou Enter | Redesenha o menu com o estado atual |
| 2 | Simula um carro chegando na entrada |
| 3 | Simula um carro saindo |
| 4 | Pausa/retoma os sensores automáticos |
| 0 | Encerra (Ctrl+C e Ctrl+D também encerram de forma segura) |

O menu não se atualiza sozinho: o estado muda em segundo plano e aparece no próximo
redesenho. Os comandos são enviados ao controlador e atendidos em ordem; o resultado
(liberado/negado) aparece no log.

## Configuração (`config.txt`)

| Chave | Faixa | Padrão | Significado |
|---|---|---|---|
| `total_vagas` | 1–1000 | 10 | Número de vagas |
| `intervalo_sensor` | 1–60 | 3 | Segundos entre leituras dos sensores |
| `sensores_ativos` | 0 ou 1 | 1 | Sensores ligados ao iniciar |

Formato `chave=valor`, `#` para comentários. Valor inválido, chave desconhecida ou
arquivo inexistente não derrubam o programa: ele usa o padrão e registra `AVISO`/`ERRO` no log.

## Log (`log.txt`)

Formato: `[AAAA-MM-DD HH:MM:SS] [TIPO] mensagem`. O arquivo acumula execuções; cada uma
começa com `=== Nova execução ===`. Tipos: `INICIO`, `CONFIG`, `ENTRADA`, `NEGADO`, `SAIDA`,
`CANCELA`, `ERRO`, `AVISO`, `COMANDO`, `FIM`. O `log.txt` deste repositório é de uma execução
de teste com `config_demo.txt`.

## Arquitetura

Um processo com 4 threads. Duas filas produtor-consumidor fazem a comunicação.

```
 [sensores]  periódica: a cada intervalo_sensor seg sorteia ENTRADA ou SAIDA
      │
      ▼
  fila de eventos  (buffer circular + mutex + cond nao_vazia/nao_cheia)
      ▲                              │
 [main / menu]  comandos manuais     ▼
                              [controlador]  reativo: aplica a regra das vagas
                                             e abre/fecha as cancelas
                                     │
                                     ▼
                                fila de log ──► [logger]  grava log.txt
```

| Thread | Arquivo | Tipo (item 1.1) | Periódica / reativa |
|---|---|---|---|
| `sensores` | `src/sensores.c` | Monitoramento | Periódica (`pthread_cond_timedwait`) |
| `controlador` | `src/controlador.c` | Atuação (cancelas) | Reativa (bloqueia na fila) |
| `logger` | `src/logger.c` | Serviço (registro) | Reativa (bloqueia na fila) |
| `main` | `src/main.c` | Serviço (interface) | Reativa (entrada do usuário) |

| Arquivo | Conteúdo |
|---|---|
| `src/fila.c` | Fila produtor-consumidor: mutex + 2 variáveis de condição |
| `src/estado.c` | Estado global (vagas, cancelas, sensores) protegido por mutex |
| `src/config.c` | Leitura e validação do config |
| `src/eventos.h` | Tipos de evento e struct `Mensagem` |

**Atendimento dos eventos:** FIFO. Sensores e menu usam a mesma fila; só o controlador
consome, então as decisões sobre as vagas acontecem uma de cada vez, na ordem de chegada.

**Sincronização:**
- mutex da fila: evita condição de corrida em início/fim/quantidade;
- `nao_vazia`/`nao_cheia`: consumidor e produtor dormem em vez de espera ocupada, e nenhum
  evento é sobrescrito;
- mutex do estado: o menu nunca lê o contador no meio de uma alteração, e as vagas nunca
  ficam negativas ou acima do total;
- `cond_sensores`: acorda os sensores na hora ao pausar, retomar ou encerrar.

**Segurança e robustez:** entrada do menu validada (sem `scanf`, sem estouro de buffer,
linha longa descartada); config validado com faixa e padrão; `log.txt` com permissão
`0600`; regras impedem estado impossível; retornos de `open`/`pthread_create` verificados.

**Encerramento:** para os sensores → controlador atende o que restou na fila → logger
grava tudo → libera recursos. Nenhum evento é perdido.

## Roteiro da demonstração

Dois terminais: `./estacionamento config_demo.txt` e `tail -f log.txt`.

O `config_demo.txt` começa com os sensores pausados, então nada acontece sozinho: vocês
decidem cada entrada e saída.

1. Mostrar `config_demo.txt` (3 vagas, `sensores_ativos=0`).
2. Entradas manuais (2) até lotar → `ENTRADA` + `CANCELA` aberta/fechada no log; a 4ª → `NEGADO`.
3. Saída manual (3) → `SAIDA`, uma vaga volta.
4. Ligar os sensores (4) → a tarefa periódica gera carros sozinha a cada 3 s no `tail -f`.
   Pausar de novo (4).
5. Digitar `abc` ou `9` → opção inválida no log.
6. Trocar para `total_vagas=-5`, reiniciar → padrão usado + `AVISO`.
7. Opção 0 → encerramento limpo; `ls -l log.txt` → `-rw-------`.
8. Mostrar no código: fila (`src/fila.c`), controlador, sensores, logger.

Design e plano de implementação: pasta `docs/`.
