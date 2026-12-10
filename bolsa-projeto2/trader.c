/* trader.c — cada trader analisa o mercado, submete uma ordem e faz uma pausa. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "log.h"
#include "mercado.h"
#include "trader.h"


/* rand_r e não rand: cada thread tem a sua semente. */
static void analisar_mercado(unsigned int *minha_semente, int *acao,
                             TipoOrdem *tipo, Dinheiro *preco, int *qtd)
{
    *acao = rand_r(minha_semente) % n_acoes;
    *tipo = (rand_r(minha_semente) % 2 == 0) ? ORDEM_COMPRA : ORDEM_VENDA;
    *qtd  = 1 + rand_r(minha_semente) % 10;

    /* Entre 95% e 105% do preço atual. */
    int percentagem = 95 + rand_r(minha_semente) % 11;
    *preco = mercado_preco(*acao) * percentagem / 100;
    if (*preco < 1)
        *preco = 1;
}


static void pausa_aleatoria(unsigned int *minha_semente)
{
    long ms = 10 + rand_r(minha_semente) % 91;

    struct timespec espera = { .tv_sec = 0, .tv_nsec = ms * 1000000L };
    nanosleep(&espera, NULL);
}


static void tratar_resultado(int id, EstadoOrdem estado)
{
    if (estado == ESTADO_EXECUTADA)
        estatisticas[id].executadas++;
    else if (estado == ESTADO_ABORTADA)
        estatisticas[id].abortadas++;
    else
        estatisticas[id].rejeitadas++;
}


void *trader_thread(void *arg)
{
    int id = *(int *)arg;
    unsigned int minha_semente = semente + (unsigned int)id;

    while (!atomic_load(&a_terminar)) {
        int acao, qtd;
        TipoOrdem tipo;
        Dinheiro preco;
        char mensagem[128];

        analisar_mercado(&minha_semente, &acao, &tipo, &preco, &qtd);

        snprintf(mensagem, sizeof(mensagem), "nova ordem %s: %s %d a %lld.%02lld",
                 acoes[acao].nome,
                 (tipo == ORDEM_COMPRA) ? "compra" : "venda",
                 qtd,
                 (long long)(preco / 100), (long long)(preco % 100));
        log_evento(LOG_INFO, id, mensagem);

        /* A ordem vive nesta thread: submeter só volta quando ela terminar. */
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


/* FASE 3: por fazer. */
void *trader_cruzado_thread(void *arg)
{
    (void)arg;
    return NULL;
}
