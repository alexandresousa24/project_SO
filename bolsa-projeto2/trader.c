/*
 * trader.c — threads dos investidores (Pessoa A)
 *
 * Cada trader repete: analisar o mercado, submeter uma ordem,
 * contar o resultado e fazer uma pausa.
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
    if (*preco < 1)
        *preco = 1;     /* nunca menos de 1 cêntimo */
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
 * tratar_resultado: conta como acabou a ordem.
 * ------------------------------------------------------------------ */
static void tratar_resultado(int id, EstadoOrdem estado)
{
    if (estado == ESTADO_EXECUTADA)
        estatisticas[id].executadas++;
    else if (estado == ESTADO_ABORTADA)
        estatisticas[id].abortadas++;
    else
        estatisticas[id].rejeitadas++;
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
        snprintf(mensagem, sizeof(mensagem), "nova ordem %s: %s %d a %lld.%02lld",
                 acoes[acao].nome,
                 (tipo == ORDEM_COMPRA) ? "compra" : "venda",
                 qtd,
                 (long long)(preco / 100), (long long)(preco % 100));
        log_evento(LOG_INFO, id, mensagem);

        /* A ordem vive nesta thread; submeter só volta quando terminar. */
        Ordem ordem = {
            .id_trader = id,
            .id_acao = acao,
            .tipo = tipo,
            .preco = preco,
            .quantidade = qtd
        };
        tratar_resultado(id, mercado_submeter(&ordem));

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
