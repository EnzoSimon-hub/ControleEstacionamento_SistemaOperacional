#!/usr/bin/env bash
# integracao.sh - Testes de ponta a ponta do ./estacionamento.
# Uso: bash tests/integracao.sh ./estacionamento
# Cada cenário roda num diretório novo em /tmp (lá as permissões Unix
# funcionam; em /mnt/c no WSL não).
set -u

BIN="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
CENARIO=""

falha() { echo "FALHA [$CENARIO]: $*"; exit 1; }
novo_dir() { DIR=$(mktemp -d /tmp/estac_XXXXXX); cd "$DIR" || exit 1; }
fim_cenario() { cd /tmp && rm -rf "$DIR"; }
conta() { grep -c -- "$1" "${2:-log.txt}" || true; }
igual() { [ "$1" = "$2" ] || falha "$3: esperado '$2', obtido '$1'"; }
config() { printf 'total_vagas=%s\nintervalo_sensor=%s\nsensores_ativos=%s\n' "$1" "$2" "$3" > cfg.txt; }

# 1. Fluxo completo pelo menu: lota, nega, opções inválidas, saída, sair
CENARIO=fluxo; novo_dir
config 3 60 0
printf '2\n2\n2\n2\nabc\n9\n\n3\n0\n' | "$BIN" cfg.txt > saida.txt 2>&1
igual $? 0 "código de saída"
grep -q "Opção inválida." saida.txt || falha "faltou 'Opção inválida.' na tela"
grep -q "Encerrado." saida.txt || falha "faltou 'Encerrado.' na tela"
igual "$(conta '\[ENTRADA\]')" 3 "ENTRADA"
igual "$(conta '\[NEGADO\]')" 1 "NEGADO"
igual "$(conta '\[SAIDA\]')" 1 "SAIDA"
igual "$(conta '\[AVISO\]')" 2 "AVISO"
igual "$(conta '\[FIM\]')" 1 "FIM"
igual "$(conta '=== Nova execução ===')" 1 "marcador de execução"
igual "$(stat -c %a log.txt)" 600 "permissão do log"
DIR_FLUXO=$DIR

# 2. Segunda execução no mesmo diretório: log acumula, permissão mantida
CENARIO=segunda_execucao; cd "$DIR_FLUXO" || exit 1
printf '0\n' | "$BIN" cfg.txt > /dev/null 2>&1
igual $? 0 "código de saída"
igual "$(conta '=== Nova execução ===')" 2 "marcador de execução"
igual "$(conta '\[FIM\]')" 2 "FIM"
igual "$(stat -c %a log.txt)" 600 "permissão do log"
fim_cenario

# 3. Config inexistente: usa padrões e registra ERRO
CENARIO=config_inexistente; novo_dir
printf '0\n' | "$BIN" nao_existe.txt > /dev/null 2>&1
igual $? 0 "código de saída"
[ "$(conta '\[ERRO\]')" -ge 1 ] || falha "faltou ERRO no log"
grep -q 'total_vagas=10' log.txt || falha "não usou total_vagas padrão"
fim_cenario

# 4. Fim da entrada (Ctrl+D / EOF) encerra normalmente
CENARIO=eof; novo_dir
config 3 60 0
"$BIN" cfg.txt < /dev/null > /dev/null 2>&1
igual $? 0 "código de saída"
igual "$(conta '\[FIM\]')" 1 "FIM"
fim_cenario

# 5. Linha muito longa conta como UMA opção inválida
CENARIO=linha_longa; novo_dir
config 3 60 0
{ head -c 200 /dev/zero | tr '\0' x; printf '\n0\n'; } | "$BIN" cfg.txt > /dev/null 2>&1
igual $? 0 "código de saída"
igual "$(conta '\[AVISO\]')" 1 "AVISO"
fim_cenario

# 6. Ctrl+C (SIGINT) com o menu esperando entrada: encerra limpo e rápido
CENARIO=ctrl_c; novo_dir
config 3 60 0
mkfifo entrada
(sleep 10 > entrada) &
SEGURA=$!
"$BIN" cfg.txt < entrada > saida.txt 2>&1 &
PID=$!
sleep 1
INICIO=$(date +%s%N)
kill -INT "$PID"
wait "$PID"
RC=$?
DURACAO_MS=$(( ($(date +%s%N) - INICIO) / 1000000 ))
kill "$SEGURA" 2>/dev/null
igual $RC 0 "código de saída"
[ "$DURACAO_MS" -lt 3000 ] || falha "demorou ${DURACAO_MS} ms para encerrar"
igual "$(conta '\[FIM\]')" 1 "FIM"
fim_cenario

# 7. log.txt impossível de criar: erro em stderr e código 1
CENARIO=log_impossivel; novo_dir
config 3 60 0
mkdir log.txt
"$BIN" cfg.txt < /dev/null > saida.txt 2> erro.txt
igual $? 1 "código de saída"
grep -q "log.txt" erro.txt || falha "stderr não cita log.txt"
fim_cenario

# 8. Sensores + comandos manuais ao mesmo tempo: vagas sempre entre 0 e 2
CENARIO=concorrencia; novo_dir
config 2 1 1
( for i in $(seq 8); do echo 2; sleep 0.5; echo 3; sleep 0.5; done; echo 0 ) | "$BIN" cfg.txt > /dev/null 2>&1
igual $? 0 "código de saída"
[ "$(conta 'vagas livres')" -ge 1 ] || falha "nenhuma linha com vagas livres"
grep -o 'vagas livres -\?[0-9]*/2' log.txt | sed 's/vagas livres //; s/\/2//' \
    | awk '$1 < 0 || $1 > 2 { ruim = 1 } END { exit ruim }' \
    || falha "vagas fora da faixa 0..2"
fim_cenario

echo "integracao: OK"
