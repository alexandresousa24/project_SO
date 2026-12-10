// Ordem para fechar os mutex:
// 1 - Livro de ordens (Alexandre) -> abrir antes de entrar na clearing house
// 2 - Recurso (Vasco)
// 3 - Grafo (Vasco)
// 4 - Conta (Alexandre)
// 5 - Log (Alexandre) -> e o ultimo, pode ser chamado com qualquer outro fechado
//
// Atencao:
// - ordem_notificar() fecha o livro (1), por isso so chamar depois de libertar os recursos (2).
// - transacao.abortada e protegida pelo mutex do recurso onde a thread esta a espera.
// - a_terminar e atomico, da para ler e escrever direto sem mutex.

#ifndef BOLSA_H
#define BOLSA_H

#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <stdatomic.h>
#include <time.h>

#include "comum.h"      // limites, Dinheiro, parametros globais
#include "mercado.h"    // Acao, Ordem, estados, resultados
#include "contas.h"     // Conta
#include "clearing.h"   // Recurso, Transacao, Grafo, clearing_*, supervisor_thread
#include "log.h"        // TipoLog, log_evento
#include "trader.h"     // Estatisticas, trader_thread

#endif