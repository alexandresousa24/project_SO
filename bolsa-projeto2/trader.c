/* trader.c — cada trader analisa o mercado, submete uma ordem e faz uma pausa. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "clearing.h"
#include "contas.h"
#include "log.h"
#include "mercado.h"
#include "trader.h"

#define MAX_TENTATIVAS 3    // uma ordem abortada é repetida até 3 vezes no total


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


/* Ordem abortada: regista se as reservas voltaram e decide se tenta de novo.
 * A pausa antes de repetir evita que a vítima volte a apanhar logo os recursos
 * que acabou de largar e recrie o mesmo deadlock. */
static int decidir_repetir(int id, int tentativa, int reservas_devolvidas)
{
    char mensagem[128];

    snprintf(mensagem, sizeof(mensagem), "ordem abortada (tentativa %d/%d), reservas %s",
             tentativa, MAX_TENTATIVAS,
             reservas_devolvidas ? "devolvidas" : "POR DEVOLVER (erro)");
    log_evento(LOG_INFO, id, mensagem);

    if (tentativa >= MAX_TENTATIVAS || atomic_load(&a_terminar)) {
        log_evento(LOG_INFO, id, "desiste da ordem abortada");
        return 0;
    }

    unsigned int s = semente + (unsigned int)(id * 7919 + tentativa);
    pausa_aleatoria(&s);

    log_evento(LOG_INFO, id, "repete a ordem abortada");
    return !atomic_load(&a_terminar);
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

        /* A ordem vive nesta thread: submeter só volta quando ela terminar.
         * Se for abortada (vítima de deadlock), cria-se uma ordem nova igual. */
        for (int tentativa = 1; ; tentativa++) {
            Ordem ordem = {
                .id_trader = id,
                .id_acao = acao,
                .tipo = tipo,
                .preco = preco,
                .quantidade = qtd
            };
            EstadoOrdem estado = mercado_submeter(&ordem);

            tratar_resultado(id, estado);
            if (estado != ESTADO_ABORTADA ||
                !decidir_repetir(id, tentativa, contas_sem_reservas(id)))
                break;
        }

        pausa_aleatoria(&minha_semente);
    }

    log_evento(LOG_INFO, id, "trader terminou");
    return NULL;
}


/* ---- Fase 3: cenário de deadlock com ordens cruzadas ----
 *
 * T0 compra a ação 0 a T1 e, ao mesmo tempo, T1 compra a ação 1 a T0. Cada
 * iniciador pede primeiro o seu dinheiro e só depois o da contraparte:
 *
 *   T0: DINHEIRO(T0) ... DINHEIRO(T1)
 *   T1: DINHEIRO(T1) ... DINHEIRO(T0)
 *
 * Cada um fica com o que o outro quer: deadlock. Com -f (ordem fixa) os
 * recursos são pedidos por índice e o cenário passa sem abortos.
 *
 * As ordens são construídas à mão e entregues à Clearing House, porque uma
 * thread só pode ter uma ordem no livro de cada vez. A barreira faz os dois
 * começarem juntos. */

static pthread_barrier_t barreira;
static Ordem compras[2];    // compras[i]: T(i) compra a ação i
static Ordem vendas[2];     // vendas[i]: T(i) vende a ação 1-i (a que o outro compra)

void trader_cruzado_preparar(void)
{
    for (int i = 0; i < 2; i++) {
        int outro = 1 - i;

        compras[i] = (Ordem){ .id_trader = i, .id_acao = i, .tipo = ORDEM_COMPRA,
                              .preco = mercado_preco(i), .quantidade = 5 };
        /* Mesmo preço da compra que vai satisfazer: nada a devolver ao comprador. */
        vendas[i]  = (Ordem){ .id_trader = i, .id_acao = outro, .tipo = ORDEM_VENDA,
                              .preco = mercado_preco(outro), .quantidade = 5 };

        pthread_cond_init(&compras[i].cond, NULL);
        pthread_cond_init(&vendas[i].cond, NULL);
    }
    pthread_barrier_init(&barreira, NULL, 2);
    clearing_atraso_ms = 100;   // sem isto os 2 traders raramente ficam presos um no outro
}


void trader_cruzado_terminar(void)
{
    for (int i = 0; i < 2; i++) {
        pthread_cond_destroy(&compras[i].cond);
        pthread_cond_destroy(&vendas[i].cond);
    }
    pthread_barrier_destroy(&barreira);
    clearing_atraso_ms = 0;
}


void *trader_cruzado_thread(void *arg)
{
    int id = *(int *)arg;
    Ordem *minha_compra = &compras[id];
    Ordem *venda_do_outro = &vendas[1 - id];

    if (!contas_reservar(minha_compra) || !contas_reservar(&vendas[id])) {
        log_evento(LOG_ORDEM_REJEITADA, id, "cenário cruzado: reserva falhou");
        estatisticas[id].rejeitadas++;
        pthread_barrier_wait(&barreira);    // o outro não pode ficar preso
        return NULL;
    }

    /* Os dois só avançam quando ambos já reservaram. */
    pthread_barrier_wait(&barreira);

    for (int tentativa = 1; ; tentativa++) {
        ResultadoTransacao res = clearing_executar(minha_compra, venda_do_outro, id);

        if (res == RES_EXECUTADA) {
            estatisticas[id].executadas++;
            break;
        }

        /* Abortada: o que o mercado faria em negociar(). */
        contas_libertar(minha_compra);
        estatisticas[id].abortadas++;

        if (!decidir_repetir(id, tentativa, contas[id].saldo_res == 0))
            break;
        if (!contas_reservar(minha_compra))
            break;
    }
    return NULL;
}


/* Troca em círculo T0 -> T1 -> T2 -> T0 (-r): cada Ti entrega 5 ações da ação i ao T(i+1)
 * e recebe 5 da ação (i+2)%3. Quem chama tem de reservar as ações que entrega (ordem de venda)
 * e o dinheiro da perna que recebe: sem isso a Clearing House gasta reservas que não existem. */
int trader_anel_testar(void)
{
    Ordem ordens[N_ORDENS_CICLO];
    Ordem *lista[N_ORDENS_CICLO];
    int ok = 1;

    for (int i = 0; i < N_ORDENS_CICLO; i++) {
        ordens[i] = (Ordem){ .id_trader = i, .id_acao = i, .tipo = ORDEM_VENDA,
                             .preco = mercado_preco(i), .quantidade = 5 };
        pthread_cond_init(&ordens[i].cond, NULL);
        lista[i] = &ordens[i];
    }
    for (int i = 0; i < N_ORDENS_CICLO; i++) {
        int dest = (i + 1) % N_ORDENS_CICLO;
        ok = ok && contas_reservar(&ordens[i])
                && contas_reservar_dinheiro(dest, ordens[i].preco * ordens[i].quantidade);
    }

    ResultadoTransacao res = ok ? clearing_executar_ciclo(lista, 0) : RES_REJEITADA;
    if (res != RES_EXECUTADA) {
        /* Devolve tudo, como faz o mercado quando a ordem falha. */
        for (int i = 0; i < N_ORDENS_CICLO; i++) {
            contas_libertar(&ordens[i]);
            contas_devolver_dinheiro((i + 1) % N_ORDENS_CICLO,
                                     ordens[i].preco * ordens[i].quantidade);
        }
    }

    for (int i = 0; i < N_ORDENS_CICLO; i++)
        pthread_cond_destroy(&ordens[i].cond);

    printf("Troca em círculo: %s\n", res == RES_EXECUTADA ? "executada" : "NÃO executada");
    return res == RES_EXECUTADA;
}
