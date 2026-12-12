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

// Cenários de deadlock forçado: -x (cruzado, 2 traders) e -m (multilateral, 3).
void trader_cenario_preparar(void);
void *trader_cruzado_thread(void *arg);
void *trader_multi_thread(void *arg);
void trader_cenario_terminar(void);     // devolve o que ficou reservado

#endif
