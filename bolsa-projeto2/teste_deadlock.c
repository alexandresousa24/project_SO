#include <stdio.h>
#include <stdlib.h>
#include "bolsa.h"

#define RODADAS 40
#define PRECO   100
#define QTD     1

// Variáveis globais que normalmente estão no main.c
Conta        contas[MAX_TRADERS];
Acao         acoes[MAX_ACOES];
Recurso      recursos[MAX_RECURSOS];
Transacao    transacoes[MAX_TRADERS];
Grafo        grafo_espera;
Estatisticas estatisticas[MAX_TRADERS];

atomic_int a_terminar = 0;
int n_traders = 2, n_acoes = 1, n_corretoras = 1;
int duracao_seg = 0, periodo_sup_ms = 20, modo_ordem_fixa = 0;
int atraso_aquisicao_ms = 2;     // força o deadlock cruzado
int tempo_liquidacao_ms = 0;
unsigned int semente = 1;

static pthread_barrier_t barreira;

typedef struct {
    Ordem *compra, *venda;
    int iniciador;
    ResultadoTransacao res;
} Tarefa;


static void *correr(void *arg)
{
    Tarefa *t = arg;

    pthread_barrier_wait(&barreira);
    t->res = clearing_executar(t->compra, t->venda, t->iniciador);
    return NULL;
}


static Ordem nova_ordem(int trader, TipoOrdem tipo)
{
    Ordem o = { .id_trader = trader, .id_acao = 0, .tipo = tipo,
                .preco = PRECO, .quantidade = QTD, .estado = ESTADO_PENDENTE };
    return o;
}


// Verifica se os totais batem certo com os iniciais e se não sobrou nada reservado
static int totais_ok(void)
{
    Dinheiro dinheiro = 0;
    long acoes_tot = 0;

    for (int i = 0; i < 2; i++) {
        if (contas[i].saldo_res != 0 || contas[i].acoes_res[0] != 0)
            return 0;
        dinheiro += contas[i].saldo_disp;
        acoes_tot += contas[i].acoes_disp[0];
    }
    return dinheiro == 2 * SALDO_INICIAL && acoes_tot == 2L * ACOES_INICIAIS;
}


// Devolve 1 se houve aborto, 0 se correu sem deadlock ou -1 se algo falhou
static int rodada(void)
{
    Ordem c1 = nova_ordem(0, ORDEM_COMPRA), v1 = nova_ordem(0, ORDEM_VENDA);
    Ordem c2 = nova_ordem(1, ORDEM_COMPRA), v2 = nova_ordem(1, ORDEM_VENDA);
    Tarefa a = { &c1, &v2, 0, RES_REJEITADA };   // o trader 0 compra ao 1 e inicia a transação
    Tarefa b = { &c2, &v1, 1, RES_REJEITADA };   // o trader 1 compra ao 0 e inicia a transação
    pthread_t ta, tb;

    if (!contas_reservar(&c1) || !contas_reservar(&v1) ||
        !contas_reservar(&c2) || !contas_reservar(&v2))
        return -1;

    pthread_barrier_init(&barreira, NULL, 2);
    pthread_create(&ta, NULL, correr, &a);
    pthread_create(&tb, NULL, correr, &b);
    pthread_join(ta, NULL);
    pthread_join(tb, NULL);
    pthread_barrier_destroy(&barreira);

    // A clearing house não mexe nas reservas quando não executa, por isso essa transação devolve tudo
    if (a.res != RES_EXECUTADA) { contas_libertar(&c1); contas_libertar(&v2); }
    if (b.res != RES_EXECUTADA) { contas_libertar(&c2); contas_libertar(&v1); }

    if (!totais_ok())
        return -1;
    return (a.res == RES_ABORTADA || b.res == RES_ABORTADA);
}


static int fase(const char *nome, int ordem_fixa, int *abortos)
{
    *abortos = 0;
    modo_ordem_fixa = ordem_fixa;

    for (int i = 0; i < RODADAS; i++) {
        int r = rodada();
        if (r < 0) {
            printf("%s: rodada %d FALHOU (totais ou reservas erradas)\n", nome, i);
            return 0;
        }
        *abortos += r;
    }
    printf("%s: %d rodadas, %d com deadlock resolvido, totais OK\n",
           nome, RODADAS, *abortos);
    return 1;
}


int main(void)
{
    pthread_t sup;
    int abortos_livre, abortos_fixa, ok = 1;

    log_init("teste_deadlock.log");
    contas_init(2, 1);
    mercado_init(1);
    clearing_init(2, 1);
    pthread_create(&sup, NULL, supervisor_thread, NULL);

    ok &= fase("Teste 8  (ordem livre)", 0, &abortos_livre);
    ok &= fase("Teste 10 (ordem fixa) ", 1, &abortos_fixa);

    if (abortos_livre == 0) {
        printf("Teste 8: nenhum deadlock apareceu\n");
        ok = 0;
    }
    if (abortos_fixa != 0) {
        printf("Teste 10: houve deadlock com a ordem fixa\n");
        ok = 0;
    }

    atomic_store(&a_terminar, 1);
    clearing_acordar_todos();
    pthread_join(sup, NULL);

    clearing_destruir();
    mercado_destruir();
    contas_destruir();
    log_fechar();

    printf(ok ? "TESTE: OK\n" : "TESTE: FALHOU\n");
    return ok ? 0 : 1;
}