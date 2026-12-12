#ifndef CONTAS_H
#define CONTAS_H

#include <stddef.h>
#include "comum.h"
#include "mercado.h"

typedef struct {
    int id_corretora;
    Dinheiro saldo_disp;
    Dinheiro saldo_res;
    int acoes_disp[MAX_ACOES];
    int acoes_res[MAX_ACOES];
    pthread_mutex_t mutex;  // nível 4
} Conta;

extern Conta contas[MAX_TRADERS];

void contas_init(int num_contas, int num_acoes);
void contas_destruir(void);
int contas_reservar(const Ordem *ordem);     // devolve 1 se reservou ou 0 se não chegar
void contas_libertar(const Ordem *ordem);    // devolve a reserva do que falta executar
int contas_sem_reservas(int conta);          // devolve 1 se não tiver saldo nem ações reservadas
void contas_devolver_dinheiro(int conta, Dinheiro valor);
Dinheiro contas_dinheiro_reservado(int conta);
void contas_descrever(int conta, char *buf, size_t tamanho);  // carteira em texto
void contas_liquidar_dinheiro(int origem, int destino, Dinheiro valor);
void contas_liquidar_acoes(int origem, int destino, int id_acao, int quantidade);

#endif