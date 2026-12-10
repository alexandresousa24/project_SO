# Makefile do TP2 — combinem-no os dois
# make         compila ./bolsa
# make tsan    compila ./bolsa_tsan com ThreadSanitizer (teste 14)
# make clean   apaga o que foi compilado
#
# clearing.c e supervisor.c são da Pessoa B: até existirem, o "make"
# compila os ficheiros da A mas falha na ligação final.

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -g -pthread -D_POSIX_C_SOURCE=200809L
LDFLAGS = -pthread

SRCS = main.c log.c contas.c mercado.c trader.c clearing.c supervisor.c
OBJS = $(SRCS:.c=.o)

all: bolsa

bolsa: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

# se algum header mudar, recompila tudo
HDRS = $(wildcard *.h)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $<

tsan:
	$(CC) $(CFLAGS) -fsanitize=thread -O1 -o bolsa_tsan $(SRCS)

clean:
	rm -f $(OBJS) bolsa bolsa_tsan

.PHONY: all tsan clean
