/*
 * contas.c — contas dos investidores (Pessoa A)
 *
 * Por agora só inicializar e destruir.
 * As funções marcadas FASE 2 ficam para depois.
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


/* ===================== FASE 2 (deixar para depois) =====================
 * Falta também reservar/libertar saldo e ações, e os totais finais.
 */

void contas_liquidar_dinheiro(int origem, int destino, Dinheiro valor)
{
    (void)origem; (void)destino; (void)valor;
}

void contas_liquidar_acoes(int origem, int destino, int id_acao, int quantidade)
{
    (void)origem; (void)destino; (void)id_acao; (void)quantidade;
}
