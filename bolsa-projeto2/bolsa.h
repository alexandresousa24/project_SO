/* bolsa.h — junta os headers de todos os modulos.
 * Quem precisa de tudo (main.c, Clearing House) inclui so este.
 */
#ifndef BOLSA_H
#define BOLSA_H

#include <stdio.h>
#include <time.h>

/* Ordem dos mutex (fechar sempre por ordem crescente):
 * 1: Livro de ordens (Alexandre) -> abrir antes de entrar na Clearing House
 * 2: Recurso (Vasco)
 * 3: Grafo (Vasco)
 * 4: Conta (Alexandre)
 * 5: Log (Alexandre)
 *
 * A ordem fixa evita a espera circular (condicao 4 do interbloqueio).
 *
 * Notas:
 * - ordem_notificar() fecha o livro (1), chamar so depois de libertar recursos (2).
 * - transacao.abortada e protegida pelo mutex do recurso onde a thread espera.
 * - a_terminar e atomico (ler/escrever sem mutex).
 */

#include "comum.h"
#include "log.h"
#include "mercado.h"
#include "contas.h"
#include "clearing.h"
#include "trader.h"

#endif
