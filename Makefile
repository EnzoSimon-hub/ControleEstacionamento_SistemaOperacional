# Makefile do Mini SO de Estacionamento
#   make             -> compila ./estacionamento
#   make test        -> compila e roda os testes de unidade (tests/test_*.c)
#   make integracao  -> roda o programa inteiro em cenários (tests/integracao.sh)
#   make sanitize    -> roda todos os testes com -fsanitize=thread e address
#   make clean       -> apaga build/ e o executável
# EXTRA permite acrescentar flags (ex.: make test EXTRA=-fsanitize=thread)

CC      = gcc
EXTRA  ?=
CFLAGS  = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -pthread -g $(EXTRA)
LDFLAGS = -pthread $(EXTRA)

HEADERS  := $(wildcard src/*.h)
LIB_SRCS := $(filter-out src/main.c,$(wildcard src/*.c))
LIB_OBJS := $(patsubst src/%.c,build/%.o,$(LIB_SRCS))
TESTS    := $(patsubst tests/%.c,build/%,$(wildcard tests/test_*.c))

ifneq ($(wildcard src/main.c),)
all: estacionamento
else
all:
	@echo "src/main.c ainda nao existe"
endif

estacionamento: $(LIB_OBJS) build/main.o
	$(CC) -o $@ $^ $(LDFLAGS)

build/%.o: src/%.c $(HEADERS) | build
	$(CC) $(CFLAGS) -c $< -o $@

build/test_%: tests/test_%.c $(LIB_OBJS) $(HEADERS) $(wildcard tests/*.h) | build
	$(CC) $(CFLAGS) $< $(LIB_OBJS) -o $@ $(LDFLAGS)

test: $(TESTS)
	@set -e; for t in $(TESTS); do ./$$t; done

integracao: estacionamento
	bash tests/integracao.sh ./estacionamento

# Recompila tudo com detectores de condição de corrida e de erros de memória
sanitize:
	$(MAKE) clean
	$(MAKE) test integracao EXTRA=-fsanitize=thread
	$(MAKE) clean
	$(MAKE) test integracao EXTRA="-fsanitize=address,undefined"
	$(MAKE) clean

build:
	mkdir -p build

clean:
	rm -rf build estacionamento

.PHONY: all test integracao sanitize clean
