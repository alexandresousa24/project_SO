#ifndef BOLSA_H
#define BOLSA_H

#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <stdatomic.h>
#include <time.h>

/* Ordem dos mutex (fechar sempre por ordem crescente):
 * 1: Livro de ordens (Alexandre) -> abrir antes de entrar na Clearing House
 * 2: Recurso (Vasco)
 * 3: Grafo (Vasco)
 * 4: Conta (Alexandre)
 * 5: Log (Alexandre)
 *
 * Notas:
 * - ordem_notificar() fecha o livro (1), chamar so depois de libertar recursos (2).
 * - transacao.abortada e protegida pelo mutex do recurso onde a thread espera.
 * - a_terminar e atomico (ler/escrever sem mutex).
 */

#define MAX_TRADERS     256
#define MAX_ACOES       16
#define MAX_CORRETORAS  8
#define MAX_REC_TRANS   6       // troca em circulo entre 3 traders
#define N_ORDENS_CICLO  3
#define MAX_RECURSOS    (MAX_TRADERS * (1 + MAX_ACOES))

#define ID_SUPERVISOR   (-1)    // id_thread nos logs da supervisora

// Dinheiro em centimos para evitar erros de arredondamento na verificacao final
typedef int64_t Dinheiro;
#define SALDO_INICIAL   ((Dinheiro)1000000)   // 10 000,00
#define ACOES_INICIAIS  100

typedef enum {
    ORDEM_COMPRA,
    ORDEM_VENDA
} TipoOrdem;

typedef enum {
    ESTADO_PENDENTE,
    ESTADO_EXECUTADA,
    ESTADO_REJEITADA,
    ESTADO_ABORTADA
} EstadoOrdem;

typedef enum {
    RES_EXECUTADA,
    RES_REJEITADA,
    RES_ABORTADA
} ResultadoTransacao;

typedef enum {
    LOG_TRANSACAO_OK,
    LOG_ORDEM_REJEITADA,
    LOG_BLOQUEIO_TEMP,
    LOG_DEADLOCK_DETETADO,
    LOG_ROLLBACK,
    LOG_INFO                // mensagens gerais (arranque, fim, traders)
} TipoLog;

extern const char *const log_nomes[];

// Estruturas do Mercado e Contas (Alexandre)
typedef struct Ordem {
    int id_trader;
    int id_acao;
    TipoOrdem tipo;
    Dinheiro preco;
    int quantidade;
    EstadoOrdem estado;     // protegido pelo mutex do livro
    pthread_cond_t cond;    // acorda o trader quando o estado muda
    struct Ordem *prox;
} Ordem;

typedef struct {
    char nome[16];
    Dinheiro preco_atual;
    Ordem *compras;
    Ordem *vendas;
    pthread_mutex_t mutex;  // Nivel 1
} Acao;

typedef struct {
    int id_corretora;
    Dinheiro saldo_disp;
    Dinheiro saldo_res;
    int acoes_disp[MAX_ACOES];
    int acoes_res[MAX_ACOES];
    pthread_mutex_t mutex;  // Nivel 4
} Conta;

// Estruturas da Clearing House e Supervisora (Vasco)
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

// Contadores de cada trader. So a propria thread escreve, o main le depois do join.
typedef struct {
    int executadas;
    int rejeitadas;         // inclui as que expiraram no livro
    int abortadas;
} Estatisticas;

// Indices dos recursos
#define REC_DINHEIRO(conta)         (conta)
#define REC_ACOES(conta, acao)      (MAX_TRADERS + (conta) * MAX_ACOES + (acao))

// Variaveis globais (definidas em main.c)
extern Conta contas[MAX_TRADERS];
extern Acao acoes[MAX_ACOES];
extern Recurso recursos[MAX_RECURSOS];
extern Transacao transacoes[MAX_TRADERS];
extern Grafo grafo_espera;
extern Estatisticas estatisticas[MAX_TRADERS];

extern atomic_int a_terminar;
extern int n_traders;
extern int n_acoes;
extern int n_corretoras;
extern int duracao_seg;
extern int periodo_sup_ms;
extern int modo_ordem_fixa;
extern unsigned int semente;

// Funcoes da Clearing House e Supervisora (Vasco)
void clearing_init(int num_contas, int num_acoes);
void clearing_destruir(void);
ResultadoTransacao clearing_executar(Ordem *compra, Ordem *venda, int id_iniciador);
ResultadoTransacao clearing_executar_ciclo(Ordem *ordens[N_ORDENS_CICLO], int id_iniciador);
void clearing_acordar_todos(void);
void *supervisor_thread(void *arg);

// Funcoes de Contas, Ordens, Log e Traders (Alexandre)
void contas_init(int num_contas, int num_acoes);
void mercado_init(int num_acoes);
void log_init(const char *caminho);
void log_fechar(void);
void *trader_thread(void *arg);

void log_evento(TipoLog tipo, int id_thread, const char *mensagem);
void contas_liquidar_dinheiro(int origem, int destino, Dinheiro valor);
void contas_liquidar_acoes(int origem, int destino, int id_acao, int quantidade);
void ordem_notificar(Ordem *ordem, ResultadoTransacao resultado);
void contas_destruir(void);
void mercado_destruir(void);
Dinheiro mercado_preco(int id_acao);
void mercado_acordar_todos(void);
EstadoOrdem mercado_submeter(Ordem *ordem);
int contas_reservar(const Ordem *ordem);     // 1 = reservou, 0 = nao tem que chegue
void contas_libertar(const Ordem *ordem);    // devolve a reserva do que falta executar
void contas_devolver_dinheiro(int conta, Dinheiro valor);

#endif