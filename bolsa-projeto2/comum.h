#ifndef COMUM_H
#define COMUM_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>

#define MAX_TRADERS     256
#define MAX_ACOES       16
#define MAX_CORRETORAS  8

// Dinheiro em cêntimos para evitar erros de arredondamento na verificação final
typedef int64_t Dinheiro;
#define SALDO_INICIAL   ((Dinheiro)1000000)   // 10 000,00
#define ACOES_INICIAIS  100

// Parâmetros da simulação definidos no main.c
extern atomic_int a_terminar;
extern int n_traders;
extern int n_acoes;
extern int n_corretoras;
extern int duracao_seg;
extern int periodo_sup_ms;
extern int modo_ordem_fixa;
extern int modo_cruzado;
extern int modo_multi;
extern int atraso_aquisicao_ms;     // positivo só nos cenários de deadlock forçado
extern int tempo_liquidacao_ms;     // pausa com os recursos obtidos, simula a comunicação com as corretoras
extern unsigned int semente;

#endif