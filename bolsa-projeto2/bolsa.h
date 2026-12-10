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

#ifndef BOLSA_H
#define BOLSA_H

#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <stdatomic.h>
#include <time.h>

#include "comum.h"      /* limites, Dinheiro, parametros globais */
#include "mercado.h"    /* Acao, Ordem, estados, resultados */
#include "contas.h"     /* Conta */
#include "clearing.h"   /* Recurso, Transacao, Grafo, clearing_*, supervisor_thread */
#include "log.h"        /* TipoLog, log_evento */
#include "trader.h"     /* Estatisticas, trader_thread */

#endif