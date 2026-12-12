// Ordem para fechar os mutex:
// 1. Livro de ordens, abrir antes de entrar na clearing house
// 2. Recurso
// 3. Grafo
// 4. Conta
// 5. Log, é o último e pode ser chamado com qualquer outro fechado
//
// Atenção:
// Chamar ordem_notificar só depois de libertar os recursos, porque fecha o livro de ordens.
// O campo transacao.abortada é protegido pelo mutex do recurso onde a thread está à espera.
// A variável a_terminar é atómica, dá para ler e escrever diretamente sem mutex.

#ifndef BOLSA_H
#define BOLSA_H

#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <stdatomic.h>
#include <time.h>

#include "comum.h"      // limites e parâmetros globais
#include "mercado.h"    // ações, ordens e estados do mercado
#include "contas.h"     // contas e saldos
#include "clearing.h"   // clearing house, grafo e supervisora
#include "log.h"        // registo de eventos
#include "trader.h"     // estatísticas e thread dos traders

#endif