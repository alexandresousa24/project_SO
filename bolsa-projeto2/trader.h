/* trader.h — threads dos investidores (Alexandre). */
#ifndef TRADER_H
#define TRADER_H

#include "comum.h"

// Contadores de cada trader. So a propria thread escreve, o main le depois do join.
typedef struct {
    int executadas;
    int rejeitadas;         // inclui as que expiraram no livro
    int abortadas;
} Estatisticas;

extern Estatisticas estatisticas[MAX_TRADERS];

void *trader_thread(void *arg);

// Cenário da fase 3: dois traders com ordens cruzadas (ver trader.c).
void trader_cruzado_preparar(void);
void *trader_cruzado_thread(void *arg);
void trader_cruzado_terminar(void);

// Troca em círculo entre 3 traders (-r): 1 se executou.
int trader_anel_testar(void);

#endif
