/* comum.h — limites, tipos e parâmetros que vários módulos usam. */
#ifndef COMUM_H
#define COMUM_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>

#define MAX_TRADERS     256
#define MAX_ACOES       16
#define MAX_CORRETORAS  8

// Dinheiro em centimos para evitar erros de arredondamento na verificacao final
typedef int64_t Dinheiro;
#define SALDO_INICIAL   ((Dinheiro)1000000)   // 10 000,00
#define ACOES_INICIAIS  100

// Parametros da simulacao (definidos em main.c)
extern atomic_int a_terminar;
extern int n_traders;
extern int n_acoes;
extern int n_corretoras;
extern int duracao_seg;
extern int periodo_sup_ms;
extern int modo_ordem_fixa;
extern int modo_cruzado;
extern int modo_multi;
extern int atraso_aquisicao_ms;     // > 0 so nos cenarios de deadlock forcado
extern unsigned int semente;

#endif
