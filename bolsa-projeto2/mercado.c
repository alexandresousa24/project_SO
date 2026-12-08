/*
 * mercado.c — ações e livros de ordens (Pessoa A)
 *
 * Por agora: inicializar, destruir, ler o preço e acordar todos.
 * As funções marcadas FASE 2 ficam para depois.
 */
#include <stdio.h>    /* snprintf */
#include "bolsa.h"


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
 * ------------------------------------------------------------------ */
void mercado_destruir(void)
{
    /* FASE 2: libertar também as ordens que ficaram nos livros. */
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


/* ===================== FASE 2 (deixar para depois) =====================
 * Falta também criar e submeter ordens.
 */

void ordem_notificar(Ordem *ordem, ResultadoTransacao resultado)
{
    (void)ordem; (void)resultado;
}
