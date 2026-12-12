/* contas.c — nunca se fecham dois mutex de conta ao mesmo tempo, por isso não há deadlock entre contas. */
#include <stdio.h>
#include "contas.h"


void contas_init(int num_contas, int num_acoes)
{
    for (int i = 0; i < num_contas; i++) {
        contas[i].id_corretora = i % n_corretoras;
        contas[i].saldo_disp = SALDO_INICIAL;
        contas[i].saldo_res = 0;

        for (int j = 0; j < MAX_ACOES; j++) {
            contas[i].acoes_disp[j] = (j < num_acoes) ? ACOES_INICIAIS : 0;
            contas[i].acoes_res[j] = 0;
        }

        pthread_mutex_init(&contas[i].mutex, NULL);
    }
}


void contas_destruir(void)
{
    for (int i = 0; i < n_traders; i++)
        pthread_mutex_destroy(&contas[i].mutex);
}


int contas_reservar(const Ordem *ordem)
{
    Conta *c = &contas[ordem->id_trader];
    int ok = 0;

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


/* ordem->quantidade é o que ainda falta executar. */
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


/* Cada trader só tem uma ordem de cada vez: quando ela termina, nada deve ficar reservado. */
int contas_sem_reservas(int conta)
{
    Conta *c = &contas[conta];
    int ok;

    pthread_mutex_lock(&c->mutex);
    ok = (c->saldo_res == 0);
    for (int j = 0; j < MAX_ACOES; j++)
        if (c->acoes_res[j] != 0)
            ok = 0;
    pthread_mutex_unlock(&c->mutex);

    return ok;
}


void contas_devolver_dinheiro(int conta, Dinheiro valor)
{
    pthread_mutex_lock(&contas[conta].mutex);
    contas[conta].saldo_res -= valor;
    contas[conta].saldo_disp += valor;
    pthread_mutex_unlock(&contas[conta].mutex);
}


Dinheiro contas_dinheiro_reservado(int conta)
{
    pthread_mutex_lock(&contas[conta].mutex);
    Dinheiro reservado = contas[conta].saldo_res;
    pthread_mutex_unlock(&contas[conta].mutex);

    return reservado;
}


void contas_descrever(int conta, char *buf, size_t tamanho)
{
    Conta *c = &contas[conta];

    pthread_mutex_lock(&c->mutex);
    int usado = snprintf(buf, tamanho, "carteira: saldo %lld.%02lld, ações",
                         (long long)(c->saldo_disp / 100), (long long)(c->saldo_disp % 100));
    for (int j = 0; j < n_acoes && usado > 0 && (size_t)usado < tamanho; j++)
        usado += snprintf(buf + usado, tamanho - (size_t)usado, " %d", c->acoes_disp[j]);
    pthread_mutex_unlock(&c->mutex);
}


/* Sai do reservado da origem e entra no disponível do destino. */
void contas_liquidar_dinheiro(int origem, int destino, Dinheiro valor)
{
    pthread_mutex_lock(&contas[origem].mutex);
    contas[origem].saldo_res -= valor;
    pthread_mutex_unlock(&contas[origem].mutex);

    pthread_mutex_lock(&contas[destino].mutex);
    contas[destino].saldo_disp += valor;
    pthread_mutex_unlock(&contas[destino].mutex);
}


/* Sai do reservado da origem e entra no disponível do destino. */
void contas_liquidar_acoes(int origem, int destino, int id_acao, int quantidade)
{
    pthread_mutex_lock(&contas[origem].mutex);
    contas[origem].acoes_res[id_acao] -= quantidade;
    pthread_mutex_unlock(&contas[origem].mutex);

    pthread_mutex_lock(&contas[destino].mutex);
    contas[destino].acoes_disp[id_acao] += quantidade;
    pthread_mutex_unlock(&contas[destino].mutex);
}
