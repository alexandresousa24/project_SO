#ifndef TRADER_H
#define TRADER_H

#include "comum.h"

// Contadores de cada trader, só a própria thread escreve e o main lê depois do join
typedef struct {
    int executadas;
    int rejeitadas;         // inclui as que expiraram no livro
    int abortadas;
} Estatisticas;

extern Estatisticas estatisticas[MAX_TRADERS];

void *trader_thread(void *arg);

// Funções para os cenários de deadlock forçado cruzado e multilateral
void trader_cenario_preparar(void);
void *trader_cruzado_thread(void *arg);
void *trader_multi_thread(void *arg);
void trader_cenario_terminar(void);     // devolve o que ficou reservado

#endif