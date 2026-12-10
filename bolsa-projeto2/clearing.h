/* clearing.h — Clearing House e supervisora (Vasco). Mutex de niveis 2 e 3. */
#ifndef CLEARING_H
#define CLEARING_H

#include "comum.h"
#include "mercado.h"    // Ordem, ResultadoTransacao

#define MAX_REC_TRANS   9       // troca em circulo entre 3 traders (ate 9 recursos)
#define N_ORDENS_CICLO  3
#define MAX_RECURSOS    (MAX_TRADERS * (1 + MAX_ACOES))

typedef struct {
    int dono;               // id da transacao detentora, ou -1 se livre
    pthread_mutex_t mutex;  // Nivel 2
    pthread_cond_t cond;
} Recurso;

typedef struct {
    int id;                             // igual ao id_trader
    int rec_necessarios[MAX_REC_TRANS];
    int num_necessarios;
    int rec_obtidos[MAX_REC_TRANS];     // para fazer rollback se abortar
    int num_obtidos;
    int rec_espera;                     // recurso em espera, ou -1
    int abortada;                       // 1 se marcada vitima pela supervisora
    int num_abortos;                    // contador para evitar starvation
} Transacao;

typedef struct {
    int dono_de[MAX_RECURSOS];          // id_transacao ou -1
    int espera_de[MAX_TRADERS];         // id_recurso ou -1
    pthread_mutex_t mutex;              // Nivel 3
} Grafo;

// Indices dos recursos
#define REC_DINHEIRO(conta)         (conta)
#define REC_ACOES(conta, acao)      (MAX_TRADERS + (conta) * MAX_ACOES + (acao))

/* Pausa (ms) depois de cada recurso obtido. 0 em producao; o cenario cruzado (-x)
 * liga-a em runtime para os dois traders ficarem mesmo a meio da aquisicao. */
extern int clearing_atraso_ms;

extern Recurso recursos[MAX_RECURSOS];
extern Transacao transacoes[MAX_TRADERS];
extern Grafo grafo_espera;

void clearing_init(int num_contas, int num_acoes);
void clearing_destruir(void);
ResultadoTransacao clearing_executar(Ordem *compra, Ordem *venda, int id_iniciador);
ResultadoTransacao clearing_executar_ciclo(Ordem *ordens[N_ORDENS_CICLO], int id_iniciador);
void clearing_acordar_todos(void);
void *supervisor_thread(void *arg);

#endif