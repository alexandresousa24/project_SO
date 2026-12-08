/*
 * trader.c — threads dos investidores (Pessoa A)
 *
 * Por agora o trader ainda NÃO compra nem vende.
 * Só repete: analisar o mercado, escrever no log, fazer uma pausa.
 */
#include <stdio.h>    /* snprintf */
#include <stdlib.h>   /* rand_r */
#include <time.h>     /* nanosleep */
#include "bolsa.h"


/* ------------------------------------------------------------------
 * analisar_mercado: escolhe ao acaso o que fazer.
 * Usa rand_r (e não rand) porque cada thread tem a sua semente.
 * ------------------------------------------------------------------ */
static void analisar_mercado(unsigned int *minha_semente, int *acao,
                             TipoOrdem *tipo, Dinheiro *preco, int *qtd)
{
    *acao = rand_r(minha_semente) % n_acoes;
    *tipo = (rand_r(minha_semente) % 2 == 0) ? ORDEM_COMPRA : ORDEM_VENDA;
    *qtd  = 1 + rand_r(minha_semente) % 10;                 /* 1 a 10 */

    /* Preço atual mais ou menos 5% (entre 95% e 105%). */
    int percentagem = 95 + rand_r(minha_semente) % 11;
    *preco = mercado_preco(*acao) * percentagem / 100;
}


/* ------------------------------------------------------------------
 * pausa_aleatoria: espera de 10 a 100 ms entre ordens.
 * ------------------------------------------------------------------ */
static void pausa_aleatoria(unsigned int *minha_semente)
{
    long ms = 10 + rand_r(minha_semente) % 91;

    /* 1 ms = 1 000 000 ns */
    struct timespec espera = { .tv_sec = 0, .tv_nsec = ms * 1000000L };
    nanosleep(&espera, NULL);
}


/* ------------------------------------------------------------------
 * trader_thread: função de cada thread de trader.
 * arg aponta para o id do trader.
 * ------------------------------------------------------------------ */
void *trader_thread(void *arg)
{
    int id = *(int *)arg;

    /* Semente diferente para cada trader. */
    unsigned int minha_semente = semente + (unsigned int)id;

    /* Repete até o main mandar parar. */
    while (!atomic_load(&a_terminar)) {
        int acao, qtd;
        TipoOrdem tipo;
        Dinheiro preco;
        char mensagem[128];

        analisar_mercado(&minha_semente, &acao, &tipo, &preco, &qtd);

        /* O preço está em cêntimos: /100 dá os euros, %100 os cêntimos. */
        snprintf(mensagem, sizeof(mensagem), "a analisar %s: %s %d a %lld.%02lld",
                 acoes[acao].nome,
                 (tipo == ORDEM_COMPRA) ? "compra" : "venda",
                 qtd,
                 (long long)(preco / 100), (long long)(preco % 100));
        log_evento(LOG_INFO, id, mensagem);

        /* FASE 2: aqui criar a ordem, submetê-la e tratar o resultado. */

        pausa_aleatoria(&minha_semente);
    }

    log_evento(LOG_INFO, id, "trader terminou");
    return NULL;
}


/* FASE 3: cenário de ordens cruzadas (teste de deadlock). */
void *trader_cruzado_thread(void *arg)
{
    (void)arg;
    return NULL;
}
