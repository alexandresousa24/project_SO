#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "clearing.h"
#include "contas.h"
#include "log.h"
#include "mercado.h"
#include "trader.h"

#define MAX_TENTATIVAS 3    // uma ordem abortada é repetida até 3 vezes no total
#define ORDENS_POR_CARTEIRA 10  // de quantas em quantas ordens se regista a carteira


static void analisar_mercado(unsigned int *minha_semente, int *acao,
                             TipoOrdem *tipo, Dinheiro *preco, int *qtd)
{
    *acao = rand_r(minha_semente) % n_acoes;
    *qtd  = 1 + rand_r(minha_semente) % 10;

    mercado_oscilar(*acao, rand_r(minha_semente) % 11 - 5);    // oscilação até 0,5%
    Dinheiro atual = mercado_preco(*acao);
    Dinheiro media = mercado_media(*acao);

    // Compra abaixo da média e vende acima para puxar o preço ao equilíbrio
    // Em 30% dos casos escolhe ao acaso para haver sempre contrapartes no livro
    *tipo = (rand_r(minha_semente) % 2 == 0) ? ORDEM_COMPRA : ORDEM_VENDA;
    if (atual != media && rand_r(minha_semente) % 10 < 7)
        *tipo = (atual > media) ? ORDEM_VENDA : ORDEM_COMPRA;

    // Define um preço entre 95% e 105% do valor atual
    int percentagem = 95 + rand_r(minha_semente) % 11;
    *preco = atual * percentagem / 100;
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


// A pausa antes de repetir evita que a vítima volte a agarrar logo os mesmos recursos e recrie o deadlock
static int decidir_repetir(int id, int tentativa, const char *reservas)
{
    char mensagem[128];

    snprintf(mensagem, sizeof(mensagem), "ordem abortada (tentativa %d/%d), reservas %s",
             tentativa, MAX_TENTATIVAS, reservas);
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

    for (int n = 1; !atomic_load(&a_terminar); n++) {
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

        // A ordem fica nesta thread até terminar e é recriada se for abortada por deadlock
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
                !decidir_repetir(id, tentativa,
                                 contas_sem_reservas(id) ? "devolvidas" : "POR DEVOLVER (erro)"))
                break;
        }

        if (n % ORDENS_POR_CARTEIRA == 0) {
            char carteira[256];
            contas_descrever(id, carteira, sizeof(carteira));
            log_evento(LOG_INFO, id, carteira);
        }

        pausa_aleatoria(&minha_semente);
    }

    log_evento(LOG_INFO, id, "trader terminou");
    return NULL;
}


// Cenário de deadlock cruzado onde T0 compra a ação 0 a T1 e T1 compra a ação 1 a T0
// Cada trader pede primeiro o seu dinheiro e depois o do outro, gerando espera mútua
// As ordens são criadas à mão porque cada thread só pode ter uma ordem ativa no livro

static pthread_barrier_t barreira;
static Ordem compras[2];    // ordem de compra de cada trader para a sua ação
static Ordem vendas[2];     // ordem de venda da ação que o outro trader quer comprar


static Ordem ordem_de_cenario(int trader, TipoOrdem tipo, int acao)
{
    Ordem o = { .id_trader = trader, .id_acao = acao, .tipo = tipo,
                // Usa o mesmo preço na compra e na venda para não haver troco a devolver
                .preco = mercado_preco(acao), .quantidade = 5 };
    pthread_cond_init(&o.cond, NULL);
    return o;
}


static void reservar_de_cenario(Ordem *o)
{
    // As contas acabaram de ser criadas e têm sempre saldo e ações suficientes
    if (!contas_reservar(o)) {
        fprintf(stderr, "cenário: reserva falhou\n");
        exit(1);
    }
}


static void libertar_pendente(Ordem *o)
{
    if (o->quantidade > 0)
        contas_libertar(o);
    o->quantidade = 0;
    pthread_cond_destroy(&o->cond);
}


// Cenário multilateral com três traders em espera circular
// T0 vende a ação 0 a T1, T1 vende a ação 1 a T2 e T2 vende a ação 2 a T0

static Ordem ciclo_vendas[N_ORDENS_CICLO][N_ORDENS_CICLO];     // indexado por iniciador e perna do ciclo
static Ordem ciclo_compras[N_ORDENS_CICLO][N_ORDENS_CICLO];


void trader_cenario_preparar(void)
{
    if (modo_multi) {
        for (int i = 0; i < N_ORDENS_CICLO; i++) {
            for (int p = 0; p < N_ORDENS_CICLO; p++) {
                ciclo_vendas[i][p]  = ordem_de_cenario(p, ORDEM_VENDA, p);
                ciclo_compras[i][p] = ordem_de_cenario((p + 1) % N_ORDENS_CICLO,
                                                       ORDEM_COMPRA, p);
                reservar_de_cenario(&ciclo_vendas[i][p]);
                reservar_de_cenario(&ciclo_compras[i][p]);
            }
        }
        pthread_barrier_init(&barreira, NULL, N_ORDENS_CICLO);
        return;
    }

    for (int i = 0; i < 2; i++) {
        compras[i] = ordem_de_cenario(i, ORDEM_COMPRA, i);
        vendas[i]  = ordem_de_cenario(i, ORDEM_VENDA, 1 - i);
        reservar_de_cenario(&compras[i]);
        reservar_de_cenario(&vendas[i]);
    }
    pthread_barrier_init(&barreira, NULL, 2);
}


void trader_cenario_terminar(void)
{
    if (modo_multi) {
        for (int i = 0; i < N_ORDENS_CICLO; i++) {
            for (int p = 0; p < N_ORDENS_CICLO; p++) {
                libertar_pendente(&ciclo_vendas[i][p]);
                libertar_pendente(&ciclo_compras[i][p]);
            }
        }
    } else {
        for (int i = 0; i < 2; i++) {
            libertar_pendente(&compras[i]);
            libertar_pendente(&vendas[i]);
        }
    }
    pthread_barrier_destroy(&barreira);
}


void *trader_cruzado_thread(void *arg)
{
    int id = *(int *)arg;
    Ordem *minha_compra = &compras[id];
    Ordem *venda_do_outro = &vendas[1 - id];

    pthread_barrier_wait(&barreira);

    for (int tentativa = 1; ; tentativa++) {
        ResultadoTransacao res = clearing_executar(minha_compra, venda_do_outro, id);

        if (res == RES_EXECUTADA) {
            minha_compra->quantidade = 0;
            venda_do_outro->quantidade = 0;
            estatisticas[id].executadas++;
            break;
        }

        // Devolve a reserva tal como o mercado faz quando uma ordem é abortada
        contas_libertar(minha_compra);
        estatisticas[id].abortadas++;

        int repetir = decidir_repetir(id, tentativa,
                                      contas_dinheiro_reservado(id) == 0 ? "devolvidas"
                                                                         : "POR DEVOLVER (erro)");
        if (!repetir || !contas_reservar(minha_compra)) {
            minha_compra->quantidade = 0;
            break;
        }
    }
    return NULL;
}


void *trader_multi_thread(void *arg)
{
    int id = *(int *)arg;
    Ordem *v[N_ORDENS_CICLO], *c[N_ORDENS_CICLO];

    for (int p = 0; p < N_ORDENS_CICLO; p++) {
        v[p] = &ciclo_vendas[id][p];
        c[p] = &ciclo_compras[id][p];
    }

    pthread_barrier_wait(&barreira);

    for (int tentativa = 1; ; tentativa++) {
        ResultadoTransacao res = clearing_executar_ciclo(v, c, id);

        if (res == RES_EXECUTADA) {
            for (int p = 0; p < N_ORDENS_CICLO; p++) {
                v[p]->quantidade = 0;
                c[p]->quantidade = 0;
            }
            estatisticas[id].executadas++;
            break;
        }

        estatisticas[id].abortadas++;
        // Mantém as reservas para a próxima tentativa e devolve apenas se desistir
        if (!decidir_repetir(id, tentativa, "mantidas"))
            break;
    }
    return NULL;
}