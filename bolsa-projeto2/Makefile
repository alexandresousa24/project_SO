# Makefile
# make         compila ./bolsa
# make tsan    compila ./bolsa_tsan com ThreadSanitizer
# make clean   apaga o que foi compilado

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -g -pthread -D_POSIX_C_SOURCE=200809L
LDFLAGS = -pthread

SRCS = main.c log.c contas.c mercado.c trader.c clearing.c supervisor.c
OBJS = $(SRCS:.c=.o)

all: bolsa

bolsa: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

# Recompila tudo se algum header mudar
HDRS = $(wildcard *.h)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $<

tsan:
	$(CC) $(CFLAGS) -fsanitize=thread -O1 -o bolsa_tsan $(SRCS)

clean:
	rm -f $(OBJS) bolsa bolsa_tsan teste_deadlock teste_deadlock.log

.PHONY: all tsan clean

# Testes 8 e 10 para deadlock bilateral e ordem fixa
teste_deadlock: teste_deadlock.c log.c contas.c mercado.c clearing.c supervisor.c $(HDRS)
	$(CC) $(CFLAGS) -o $@ teste_deadlock.c log.c contas.c mercado.c clearing.c supervisor.c $(LDFLAGS)

.PHONY: teste_deadlock

# Corre os cenários várias vezes e mostra uma tabela, por exemplo make testes N=30
testes: bolsa teste_deadlock
	./tests.sh $(N)

.PHONY: testes
