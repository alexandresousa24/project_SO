/* mercado.c — a Ordem pertence a quem a submete e só sai de mercado_submeter quando ninguém a usa. */
#include <errno.h>
#include <stdio.h>
#include <time.h>
#include "clearing.h"
#include "contas.h"
#include "log.h"
#include "mercado.h"

#define ESPERA_MAX_MS 500


void mercado_init(int num_acoes)
{
    for (int i = 0; i < num_acoes; i++) {
        snprintf(acoes[i].nome, sizeof(acoes[i].nome), "ACAO%d", i);
        acoes[i].preco_atual = 5000 + 1000 * i;
        acoes[i].compras = NULL;
        acoes[i].vendas = NULL;
        acoes[i].n_negocios = 0;
        acoes[i].proxima_chegada = 0;
        pthread_mutex_init(&acoes[i].mutex, NULL);
    }
}


void mercado_destruir(void)
{
    for (int i = 0; i < n_acoes; i++)
        pthread_mutex_destroy(&acoes[i].mutex);
}


Dinheiro mercado_preco(int id_acao)
{
    pthread_mutex_lock(&acoes[id_acao].mutex);
    Dinheiro preco = acoes[id_acao].preco_atual;
    pthread_mutex_unlock(&acoes[id_acao].mutex);

    return preco;
}


Dinheiro mercado_media(int id_acao)
{
    Acao *a = &acoes[id_acao];

    pthread_mutex_lock(&a->mutex);
    unsigned long n = (a->n_negocios < N_HISTORICO) ? a->n_negocios : N_HISTORICO;
    Dinheiro soma = 0;
    for (unsigned long i = 0; i < n; i++)
        soma += a->historico[i];
    Dinheiro media = (n > 0) ? soma / (Dinheiro)n : a->preco_atual;
    pthread_mutex_unlock(&a->mutex);

    return media;
}


/* Variação do preço por fatores de mercado, em milésimos (5 = +0,5%). */
void mercado_oscilar(int id_acao, int permil)
{
    Acao *a = &acoes[id_acao];

    pthread_mutex_lock(&a->mutex);
    a->preco_atual += a->preco_atual * permil / 1000;
    if (a->preco_atual < 100)
        a->preco_atual = 100;
    pthread_mutex_unlock(&a->mutex);
}


void mercado_acordar_todos(void)
{
    for (int i = 0; i < n_acoes; i++) {
        pthread_mutex_lock(&acoes[i].mutex);

        for (Ordem *o = acoes[i].compras; o != NULL; o = o->prox)
            pthread_cond_broadcast(&o->cond);
        for (Ordem *o = acoes[i].vendas; o != NULL; o = o->prox)
            pthread_cond_broadcast(&o->cond);

        pthread_mutex_unlock(&acoes[i].mutex);
    }
}


/* As funções do livro são chamadas com o mutex da ação fechado. */

static Ordem **lista_de(const Ordem *o)
{
    Acao *a = &acoes[o->id_acao];
    return (o->tipo == ORDEM_COMPRA) ? &a->compras : &a->vendas;
}

static void inserir(Ordem *o)
{
    Ordem **p = lista_de(o);
    /* Por ordem de chegada: uma ordem parcialmente executada volta ao seu lugar. */
    while (*p != NULL && (*p)->chegada < o->chegada)
        p = &(*p)->prox;

    o->prox = *p;
    *p = o;
}

static int remover(Ordem *o)
{
    for (Ordem **p = lista_de(o); *p != NULL; p = &(*p)->prox) {
        if (*p == o) {
            *p = o->prox;
            o->prox = NULL;
            return 1;
        }
    }
    return 0;
}

/* Se não está no livro, alguém a está a negociar. */
static int esta_no_livro(const Ordem *o)
{
    for (const Ordem *p = *lista_de(o); p != NULL; p = p->prox)
        if (p == o)
            return 1;
    return 0;
}

static Ordem *melhor_contraparte(const Ordem *o)
{
    Acao *a = &acoes[o->id_acao];
    Ordem *c = (o->tipo == ORDEM_COMPRA) ? a->vendas : a->compras;
    Ordem *melhor = NULL;

    for (; c != NULL; c = c->prox) {
        if (o->tipo == ORDEM_COMPRA) {
            if (c->preco <= o->preco && (melhor == NULL || c->preco < melhor->preco))
                melhor = c;
        } else {
            if (c->preco >= o->preco && (melhor == NULL || c->preco > melhor->preco))
                melhor = c;
        }
    }
    return melhor;
}


static void negociar(Ordem *minha, Ordem *outra)
{
    Acao *a = &acoes[minha->id_acao];
    Ordem *compra = (minha->tipo == ORDEM_COMPRA) ? minha : outra;
    Ordem *venda  = (minha->tipo == ORDEM_COMPRA) ? outra : minha;
    int qtd = (compra->quantidade < venda->quantidade) ? compra->quantidade
                                                       : venda->quantidade;
    char mensagem[160];

    /* Fora do livro, nenhuma outra thread a escolhe. */
    remover(outra);

    /* O mutex do livro tem de estar aberto dentro da Clearing House. */
    pthread_mutex_unlock(&a->mutex);
    ResultadoTransacao res = clearing_executar(compra, venda, minha->id_trader);
    pthread_mutex_lock(&a->mutex);

    if (res == RES_EXECUTADA) {
        compra->quantidade -= qtd;
        venda->quantidade -= qtd;

        /* O comprador reservou ao seu preço mas paga o da venda. */
        contas_devolver_dinheiro(compra->id_trader,
                                 (compra->preco - venda->preco) * qtd);
        a->preco_atual = venda->preco;
        a->historico[a->n_negocios++ % N_HISTORICO] = venda->preco;

        if (minha->quantidade == 0)
            minha->estado = ESTADO_EXECUTADA;
    } else {
        /* Só a minha ordem falha; a contraparte continua pendente. */
        contas_libertar(minha);
        minha->estado = (res == RES_ABORTADA) ? ESTADO_ABORTADA : ESTADO_REJEITADA;

        snprintf(mensagem, sizeof(mensagem), "%s: ordem %s, reserva devolvida",
                 a->nome, (res == RES_ABORTADA) ? "abortada" : "rejeitada");
        log_evento((res == RES_ABORTADA) ? LOG_ROLLBACK : LOG_ORDEM_REJEITADA,
                   minha->id_trader, mensagem);
    }

    if (outra->quantidade == 0)
        outra->estado = ESTADO_EXECUTADA;
    else
        inserir(outra);
    pthread_cond_broadcast(&outra->cond);
}


static void esperar_no_livro(Ordem *o)
{
    Acao *a = &acoes[o->id_acao];
    struct timespec limite;
    int expirou = 0;

    /* timedwait recebe a hora limite, não a duração. */
    clock_gettime(CLOCK_REALTIME, &limite);
    limite.tv_nsec += ESPERA_MAX_MS * 1000000L;
    limite.tv_sec += limite.tv_nsec / 1000000000L;
    limite.tv_nsec %= 1000000000L;

    inserir(o);
    log_evento(LOG_BLOQUEIO_TEMP, o->id_trader, "sem contraparte, ordem à espera no livro");

    while (o->estado == ESTADO_PENDENTE) {
        if (!esta_no_livro(o)) {
            /* Está a ser negociada: não se pode cancelar. */
            pthread_cond_wait(&o->cond, &a->mutex);
        } else if (expirou || atomic_load(&a_terminar)) {
            remover(o);
            contas_libertar(o);
            o->estado = ESTADO_REJEITADA;
            log_evento(LOG_ORDEM_REJEITADA, o->id_trader,
                       "ordem expirou no livro, reserva devolvida");
        } else if (pthread_cond_timedwait(&o->cond, &a->mutex, &limite) == ETIMEDOUT) {
            expirou = 1;
        }
    }
}


EstadoOrdem mercado_submeter(Ordem *ordem)
{
    Acao *a = &acoes[ordem->id_acao];

    ordem->estado = ESTADO_PENDENTE;
    ordem->prox = NULL;

    if (!contas_reservar(ordem)) {
        log_evento(LOG_ORDEM_REJEITADA, ordem->id_trader,
                   "saldo ou ações insuficientes");
        ordem->estado = ESTADO_REJEITADA;
        return ordem->estado;
    }

    pthread_cond_init(&ordem->cond, NULL);
    pthread_mutex_lock(&a->mutex);
    ordem->chegada = a->proxima_chegada++;

    while (ordem->estado == ESTADO_PENDENTE && !atomic_load(&a_terminar)) {
        Ordem *outra = melhor_contraparte(ordem);
        if (outra == NULL)
            break;
        negociar(ordem, outra);
    }

    if (ordem->estado == ESTADO_PENDENTE)
        esperar_no_livro(ordem);

    pthread_mutex_unlock(&a->mutex);
    pthread_cond_destroy(&ordem->cond);

    return ordem->estado;
}


/* O estado final é marcado em negociar(), não aqui. */
void ordem_notificar(Ordem *ordem, ResultadoTransacao resultado)
{
    (void)resultado;

    pthread_mutex_lock(&acoes[ordem->id_acao].mutex);
    pthread_cond_broadcast(&ordem->cond);
    pthread_mutex_unlock(&acoes[ordem->id_acao].mutex);
}
