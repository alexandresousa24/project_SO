/* mercado.h — acoes e livros de ordens (Alexandre). Mutex de nivel 1. */
#ifndef MERCADO_H
#define MERCADO_H

#include "comum.h"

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

extern Acao acoes[MAX_ACOES];

void mercado_init(int num_acoes);
void mercado_destruir(void);
Dinheiro mercado_preco(int id_acao);
EstadoOrdem mercado_submeter(Ordem *ordem);
void mercado_acordar_todos(void);
void ordem_notificar(Ordem *ordem, ResultadoTransacao resultado);

#endif
