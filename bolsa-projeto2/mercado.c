/*
 * mercado.c — ações e livros de ordens (Pessoa A)
 *
 * Como funciona uma ordem:
 *   1. reserva-se o dinheiro ou as ações;
 *   2. procura-se no livro uma ordem do lado contrário com preço compatível;
 *   3. havendo, tira-se do livro e manda-se o par para a Clearing House;
 *   4. o que sobrar fica no livro, à espera, no máximo ESPERA_MAX_MS.
 *
 * A Ordem pertence à thread que a criou: essa thread só sai de
 * mercado_submeter quando mais ninguém está a usar a ordem.
 */
#include <errno.h>    /* ETIMEDOUT */
#include <stdio.h>    /* snprintf */
#include <time.h>     /* clock_gettime */
#include "bolsa.h"

#define ESPERA_MAX_MS 500   /* tempo máximo de uma ordem no livro */


/* ------------------------------------------------------------------
 * mercado_init: prepara as ações, com os livros de ordens vazios.
 * ------------------------------------------------------------------ */
void mercado_init(int num_acoes)
{
    for (int i = 0; i < num_acoes; i++) {
        /* Nomes ACAO0, ACAO1, ... (snprintf nunca passa o tamanho). */
        snprintf(acoes[i].nome, sizeof(acoes[i].nome), "ACAO%d", i);

        /* Preço inicial em cêntimos: 50,00, 60,00, 70,00, ... */
        acoes[i].preco_atual = 5000 + 1000 * i;

        acoes[i].compras = NULL;
        acoes[i].vendas = NULL;

        pthread_mutex_init(&acoes[i].mutex, NULL);
    }
}


/* ------------------------------------------------------------------
 * mercado_destruir: chamada no fim, depois dos join.
 * Os livros já estão vazios: cada trader retira a sua ordem antes de sair.
 * ------------------------------------------------------------------ */
void mercado_destruir(void)
{
    for (int i = 0; i < n_acoes; i++)
        pthread_mutex_destroy(&acoes[i].mutex);
}


/* ------------------------------------------------------------------
 * mercado_preco: lê o preço atual de uma ação, de forma segura.
 * ------------------------------------------------------------------ */
Dinheiro mercado_preco(int id_acao)
{
    /* Ler sem mutex enquanto outra thread escreve é uma race condition,
     * por isso copia-se o preço com o mutex fechado. */
    pthread_mutex_lock(&acoes[id_acao].mutex);
    Dinheiro preco = acoes[id_acao].preco_atual;
    pthread_mutex_unlock(&acoes[id_acao].mutex);

    return preco;
}


/* ------------------------------------------------------------------
 * mercado_acordar_todos: usada em parar_simulacao().
 * Acorda os traders que estejam à espera de uma ordem pendente.
 * ------------------------------------------------------------------ */
void mercado_acordar_todos(void)
{
    for (int i = 0; i < n_acoes; i++) {
        pthread_mutex_lock(&acoes[i].mutex);

        /* Percorre as duas listas: cada ordem tem a sua cond. */
        for (Ordem *o = acoes[i].compras; o != NULL; o = o->prox)
            pthread_cond_broadcast(&o->cond);
        for (Ordem *o = acoes[i].vendas; o != NULL; o = o->prox)
            pthread_cond_broadcast(&o->cond);

        pthread_mutex_unlock(&acoes[i].mutex);
    }
}


/* ===================== Livro de ordens =====================
 * Todas estas funções são chamadas com o mutex da ação fechado.
 */

/* Devolve a lista (compras ou vendas) onde a ordem fica. */
static Ordem **lista_de(const Ordem *o)
{
    Acao *a = &acoes[o->id_acao];
    return (o->tipo == ORDEM_COMPRA) ? &a->compras : &a->vendas;
}

/* Põe a ordem no fim da lista (as mais antigas ficam primeiro). */
static void inserir(Ordem *o)
{
    Ordem **p = lista_de(o);
    while (*p != NULL)
        p = &(*p)->prox;

    o->prox = NULL;
    *p = o;
}

/* Tira a ordem do livro. Devolve 0 se ela não estava lá. */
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

/* Diz se a ordem está no livro (se não está, alguém a está a negociar). */
static int esta_no_livro(const Ordem *o)
{
    for (const Ordem *p = *lista_de(o); p != NULL; p = p->prox)
        if (p == o)
            return 1;
    return 0;
}

/* Procura o melhor negócio: quem compra quer a venda mais barata,
 * quem vende quer a compra mais cara. */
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


/* ------------------------------------------------------------------
 * negociar: manda a minha ordem e a da contraparte à Clearing House.
 * Entra e sai com o mutex da ação fechado.
 * ------------------------------------------------------------------ */
static void negociar(Ordem *minha, Ordem *outra)
{
    Acao *a = &acoes[minha->id_acao];
    Ordem *compra = (minha->tipo == ORDEM_COMPRA) ? minha : outra;
    Ordem *venda  = (minha->tipo == ORDEM_COMPRA) ? outra : minha;
    int qtd = (compra->quantidade < venda->quantidade) ? compra->quantidade
                                                       : venda->quantidade;
    char mensagem[160];

    /* Fora do livro, mais nenhuma thread pode escolher esta ordem. */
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

        if (minha->quantidade == 0)
            minha->estado = ESTADO_EXECUTADA;

        snprintf(mensagem, sizeof(mensagem), "%s: %d a %lld.%02lld, T%d comprou a T%d",
                 a->nome, qtd,
                 (long long)(venda->preco / 100), (long long)(venda->preco % 100),
                 compra->id_trader, venda->id_trader);
        log_evento(LOG_TRANSACAO_OK, minha->id_trader, mensagem);
    } else {
        /* Só a minha ordem falha; a contraparte continua pendente. */
        contas_libertar(minha);
        minha->estado = (res == RES_ABORTADA) ? ESTADO_ABORTADA : ESTADO_REJEITADA;

        snprintf(mensagem, sizeof(mensagem), "%s: ordem %s, reserva devolvida",
                 a->nome, (res == RES_ABORTADA) ? "abortada" : "rejeitada");
        log_evento((res == RES_ABORTADA) ? LOG_ROLLBACK : LOG_ORDEM_REJEITADA,
                   minha->id_trader, mensagem);
    }

    /* A contraparte ou ficou completa ou volta para o livro. */
    if (outra->quantidade == 0)
        outra->estado = ESTADO_EXECUTADA;
    else
        inserir(outra);
    pthread_cond_broadcast(&outra->cond);
}


/* ------------------------------------------------------------------
 * esperar_no_livro: deixa a ordem no livro até alguém a completar,
 * até o tempo acabar ou até a simulação terminar.
 * ------------------------------------------------------------------ */
static void esperar_no_livro(Ordem *o)
{
    Acao *a = &acoes[o->id_acao];
    struct timespec limite;
    int expirou = 0;

    /* pthread_cond_timedwait recebe a hora limite, não a duração. */
    clock_gettime(CLOCK_REALTIME, &limite);
    limite.tv_nsec += ESPERA_MAX_MS * 1000000L;
    limite.tv_sec += limite.tv_nsec / 1000000000L;
    limite.tv_nsec %= 1000000000L;

    inserir(o);

    while (o->estado == ESTADO_PENDENTE) {
        if (!esta_no_livro(o)) {
            /* Está a ser negociada: não se pode cancelar agora. */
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


/* ------------------------------------------------------------------
 * mercado_submeter: trata uma ordem do princípio ao fim.
 * Devolve o estado final (executada, rejeitada ou abortada).
 * ------------------------------------------------------------------ */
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

    /* Pode precisar de várias contrapartes para completar a quantidade. */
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


/* ------------------------------------------------------------------
 * ordem_notificar: usada pela Clearing House para acordar o dono.
 * O estado final é marcado em negociar(), depois de a Clearing House
 * devolver, porque só aí se sabe se a ordem ficou completa.
 * ------------------------------------------------------------------ */
void ordem_notificar(Ordem *ordem, ResultadoTransacao resultado)
{
    (void)resultado;

    pthread_mutex_lock(&acoes[ordem->id_acao].mutex);
    pthread_cond_broadcast(&ordem->cond);
    pthread_mutex_unlock(&acoes[ordem->id_acao].mutex);
}
