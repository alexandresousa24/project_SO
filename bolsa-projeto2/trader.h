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

#endif
