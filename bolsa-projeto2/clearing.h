#ifndef CLEARING_H
#define CLEARING_H

#include "comum.h"
#include "mercado.h"

#define MAX_REC_TRANS   9       // máximo numa troca em círculo; a bilateral usa 6
#define N_ORDENS_CICLO  3
#define MAX_RECURSOS    (MAX_TRADERS * (1 + MAX_ACOES) + MAX_CORRETORAS)

typedef struct {
    int dono;               // id da transação dona ou -1 se estiver livre
    pthread_mutex_t mutex;  // nível 2
    pthread_cond_t cond;
} Recurso;

typedef struct {
    int id;                             // mesmo id do trader
    int rec_necessarios[MAX_REC_TRANS];
    int num_necessarios;
    int rec_obtidos[MAX_REC_TRANS];     // recursos já agarrados para libertar se abortar
    int num_obtidos;
    int rec_espera;                     // recurso por que está à espera ou -1
    int abortada;                       // fica a 1 se a supervisora mandou abortar
    int num_abortos;                    // quantas vezes já foi abortada
} Transacao;

typedef struct {
    int dono_de[MAX_RECURSOS];          // id da transação dona ou -1
    int espera_de[MAX_TRADERS];         // id do recurso esperado ou -1
    pthread_mutex_t mutex;              // nível 3
} Grafo;

// Índices dos recursos
#define REC_DINHEIRO(conta)         (conta)
#define REC_ACOES(conta, acao)      (MAX_TRADERS + (conta) * MAX_ACOES + (acao))
#define REC_CORRETORA(c)            (MAX_TRADERS * (1 + MAX_ACOES) + (c))

extern Recurso recursos[MAX_RECURSOS];
extern Transacao transacoes[MAX_TRADERS];
extern Grafo grafo_espera;

void clearing_init(int num_contas, int num_acoes);
void clearing_destruir(void);
ResultadoTransacao clearing_executar(Ordem *compra, Ordem *venda, int id_iniciador);
ResultadoTransacao clearing_executar_ciclo(Ordem *vendas[N_ORDENS_CICLO],
                                           Ordem *compras[N_ORDENS_CICLO],
                                           int id_iniciador);
void clearing_acordar_todos(void);
void *supervisor_thread(void *arg);

#endif