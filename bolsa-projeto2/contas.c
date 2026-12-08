/*
 * contas.c — contas dos investidores (Pessoa A)
 *
 * Cada conta tem uma parte disponível e uma parte reservada. Ao criar uma
 * ordem, o dinheiro (ou as ações) passa para a parte reservada, para não
 * poder ser gasto duas vezes.
 *
 * Nunca se fecham dois mutex de conta ao mesmo tempo, por isso as contas
 * não podem causar deadlock entre si.
 */
#include "bolsa.h"


/* ------------------------------------------------------------------
 * contas_init: prepara as contas, todas com o mesmo saldo e ações.
 * ------------------------------------------------------------------ */
void contas_init(int num_contas, int num_acoes)
{
    for (int i = 0; i < num_contas; i++) {
        /* O resto da divisão distribui as contas pelas corretoras. */
        contas[i].id_corretora = i % n_corretoras;

        /* Dinheiro em cêntimos; no início não há nada reservado. */
        contas[i].saldo_disp = SALDO_INICIAL;
        contas[i].saldo_res = 0;

        /* Só as ações que existem na simulação têm quantidade. */
        for (int j = 0; j < MAX_ACOES; j++) {
            contas[i].acoes_disp[j] = (j < num_acoes) ? ACOES_INICIAIS : 0;
            contas[i].acoes_res[j] = 0;
        }

        /* NULL = atributos por defeito. */
        pthread_mutex_init(&contas[i].mutex, NULL);
    }
}


/* ------------------------------------------------------------------
 * contas_destruir: chamada no fim, depois dos join.
 * ------------------------------------------------------------------ */
void contas_destruir(void)
{
    for (int i = 0; i < n_traders; i++)
        pthread_mutex_destroy(&contas[i].mutex);
}


/* ------------------------------------------------------------------
 * contas_reservar: reserva o que a ordem precisa.
 * Compra reserva dinheiro, venda reserva ações.
 * ------------------------------------------------------------------ */
int contas_reservar(const Ordem *ordem)
{
    Conta *c = &contas[ordem->id_trader];
    int ok = 0;

    /* Verificar e reservar com o mutex fechado, num só passo. */
    pthread_mutex_lock(&c->mutex);

    if (ordem->tipo == ORDEM_COMPRA) {
        Dinheiro total = ordem->preco * ordem->quantidade;
        if (c->saldo_disp >= total) {
            c->saldo_disp -= total;
            c->saldo_res += total;
            ok = 1;
        }
    } else if (c->acoes_disp[ordem->id_acao] >= ordem->quantidade) {
        c->acoes_disp[ordem->id_acao] -= ordem->quantidade;
        c->acoes_res[ordem->id_acao] += ordem->quantidade;
        ok = 1;
    }

    pthread_mutex_unlock(&c->mutex);
    return ok;
}


/* ------------------------------------------------------------------
 * contas_libertar: devolve a reserva de uma ordem que não vai ser
 * (toda) executada. ordem->quantidade é o que ainda falta.
 * ------------------------------------------------------------------ */
void contas_libertar(const Ordem *ordem)
{
    if (ordem->tipo == ORDEM_COMPRA) {
        contas_devolver_dinheiro(ordem->id_trader,
                                 ordem->preco * ordem->quantidade);
        return;
    }

    Conta *c = &contas[ordem->id_trader];

    pthread_mutex_lock(&c->mutex);
    c->acoes_res[ordem->id_acao] -= ordem->quantidade;
    c->acoes_disp[ordem->id_acao] += ordem->quantidade;
    pthread_mutex_unlock(&c->mutex);
}


/* ------------------------------------------------------------------
 * contas_devolver_dinheiro: passa dinheiro reservado para disponível.
 * ------------------------------------------------------------------ */
void contas_devolver_dinheiro(int conta, Dinheiro valor)
{
    pthread_mutex_lock(&contas[conta].mutex);
    contas[conta].saldo_res -= valor;
    contas[conta].saldo_disp += valor;
    pthread_mutex_unlock(&contas[conta].mutex);
}


/* ------------------------------------------------------------------
 * contas_liquidar_dinheiro: paga um negócio (usada pela Clearing House).
 * Sai do dinheiro reservado da origem e entra no disponível do destino.
 * ------------------------------------------------------------------ */
void contas_liquidar_dinheiro(int origem, int destino, Dinheiro valor)
{
    pthread_mutex_lock(&contas[origem].mutex);
    contas[origem].saldo_res -= valor;
    pthread_mutex_unlock(&contas[origem].mutex);

    pthread_mutex_lock(&contas[destino].mutex);
    contas[destino].saldo_disp += valor;
    pthread_mutex_unlock(&contas[destino].mutex);
}


/* ------------------------------------------------------------------
 * contas_liquidar_acoes: entrega as ações (usada pela Clearing House).
 * Saem das reservadas da origem e entram nas disponíveis do destino.
 * ------------------------------------------------------------------ */
void contas_liquidar_acoes(int origem, int destino, int id_acao, int quantidade)
{
    pthread_mutex_lock(&contas[origem].mutex);
    contas[origem].acoes_res[id_acao] -= quantidade;
    pthread_mutex_unlock(&contas[origem].mutex);

    pthread_mutex_lock(&contas[destino].mutex);
    contas[destino].acoes_disp[id_acao] += quantidade;
    pthread_mutex_unlock(&contas[destino].mutex);
}
