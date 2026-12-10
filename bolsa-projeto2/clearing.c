#include "bolsa.h"
#include <stdlib.h>
#include <time.h>

// Adiciona um recurso a lista da transacao evitando duplicados.
// Se a lista ja estiver cheia e um erro de programacao (MAX_REC_TRANS): falha alto.
static void adicionar_recurso(Transacao *t, int id_rec) {
    for (int i = 0; i < t->num_necessarios; i++) {
        if (t->rec_necessarios[i] == id_rec) {
            return;
        }
    }
    if (t->num_necessarios >= MAX_REC_TRANS) {
        fprintf(stderr, "adicionar_recurso: MAX_REC_TRANS excedido\n");
        abort();
    }
    t->rec_necessarios[t->num_necessarios++] = id_rec;
}

// Ordena os recursos por indice crescente (usado quando modo_ordem_fixa esta ativo)
static void ordenar_recursos(Transacao *t) {
    for (int i = 1; i < t->num_necessarios; i++) {
        int chave = t->rec_necessarios[i];
        int j = i - 1;
        while (j >= 0 && t->rec_necessarios[j] > chave) {
            t->rec_necessarios[j + 1] = t->rec_necessarios[j];
            j--;
        }
        t->rec_necessarios[j + 1] = chave;
    }
}

// Regista que a transacao ja detem um recurso. Escreve sob o mutex do grafo
// para a supervisora poder ler num_obtidos/rec_obtidos sem data race.
static void registar_obtido(Transacao *t, int id_rec) {
    pthread_mutex_lock(&grafo_espera.mutex);
    t->rec_obtidos[t->num_obtidos++] = id_rec;
    pthread_mutex_unlock(&grafo_espera.mutex);
}

// Tenta adquirir um recurso logico; devolve 1 se conseguiu ou 0 se foi abortada/terminou
static int adquirir_recurso(int id_trans, int id_rec) {
    Transacao *t = &transacoes[id_trans];
    Recurso *r = &recursos[id_rec];

    pthread_mutex_lock(&r->mutex);

    // Regista no grafo que esta transacao vai esperar por este recurso (Nivel 2 -> Nivel 3)
    pthread_mutex_lock(&grafo_espera.mutex);
    t->rec_espera = id_rec;
    grafo_espera.espera_de[id_trans] = id_rec;
    pthread_mutex_unlock(&grafo_espera.mutex);

    int registou_bloqueio = 0;
    while (r->dono != -1 && !t->abortada && !atomic_load(&a_terminar)) {
        if (!registou_bloqueio) {
            registou_bloqueio = 1;
            log_evento(LOG_BLOQUEIO_TEMP, id_trans, "A aguardar recurso na Clearing House");
        }
        pthread_cond_wait(&r->cond, &r->mutex);
    }

    // Saiu da espera: atualiza o grafo (Nivel 2 -> Nivel 3)
    pthread_mutex_lock(&grafo_espera.mutex);
    t->rec_espera = -1;
    grafo_espera.espera_de[id_trans] = -1;

    if (t->abortada || atomic_load(&a_terminar)) {
        t->abortada = 0; // repoe a flag sob o mutex do recurso antes de sair
        pthread_mutex_unlock(&grafo_espera.mutex);
        pthread_mutex_unlock(&r->mutex);
        return 0;
    }

    r->dono = id_trans;
    grafo_espera.dono_de[id_rec] = id_trans;
    pthread_mutex_unlock(&grafo_espera.mutex);

    pthread_mutex_unlock(&r->mutex);
    return 1;
}

// Liberta um recurso logico e acorda quem estava a espera dele
static void libertar_recurso(int id_rec) {
    Recurso *r = &recursos[id_rec];

    pthread_mutex_lock(&r->mutex);
    pthread_mutex_lock(&grafo_espera.mutex);
    r->dono = -1;
    grafo_espera.dono_de[id_rec] = -1;
    pthread_mutex_unlock(&grafo_espera.mutex);

    pthread_cond_broadcast(&r->cond);
    pthread_mutex_unlock(&r->mutex);
}

// Liberta todos os recursos que a transacao ja tinha conseguido agarrar.
// Le num_obtidos sem mutex: so o dono da transacao o escreve.
static void libertar_obtidos(Transacao *t) {
    for (int i = t->num_obtidos - 1; i >= 0; i--) {
        libertar_recurso(t->rec_obtidos[i]);
    }
    pthread_mutex_lock(&grafo_espera.mutex);
    t->num_obtidos = 0;
    pthread_mutex_unlock(&grafo_espera.mutex);
}

// Adquire todos os recursos listados na transacao (tudo ou nada)
static int adquirir_todos(Transacao *t) {
    if (modo_ordem_fixa) {
        ordenar_recursos(t);
    }

    pthread_mutex_lock(&grafo_espera.mutex);
    t->num_obtidos = 0;
    pthread_mutex_unlock(&grafo_espera.mutex);

    for (int i = 0; i < t->num_necessarios; i++) {
        int id_rec = t->rec_necessarios[i];
        if (!adquirir_recurso(t->id, id_rec)) {
            libertar_obtidos(t);
            return 0;
        }
        registar_obtido(t, id_rec);
#ifdef TESTE_ATRASO
        int atrasar = 1;
#else
        int atrasar = modo_cruzado;     /* ligado pelo cenario -x */
#endif
        if (atrasar) {
            /* So nos testes: da tempo a outra transacao de agarrar os seus recursos,
             * para o deadlock cruzado aparecer sempre. Fora de qualquer mutex. */
            struct timespec atraso = { .tv_sec = 0, .tv_nsec = 2 * 1000000L };
            nanosleep(&atraso, NULL);
        }
    }
    return 1;
}

void clearing_init(int num_contas, int num_acoes) {
    (void)num_contas;
    (void)num_acoes;

    for (int i = 0; i < MAX_RECURSOS; i++) {
        recursos[i].dono = -1;
        pthread_mutex_init(&recursos[i].mutex, NULL);
        pthread_cond_init(&recursos[i].cond, NULL);
        grafo_espera.dono_de[i] = -1;
    }

    pthread_mutex_init(&grafo_espera.mutex, NULL);
    for (int i = 0; i < MAX_TRADERS; i++) {
        grafo_espera.espera_de[i] = -1;
        transacoes[i].id = i;
        transacoes[i].num_necessarios = 0;
        transacoes[i].num_obtidos = 0;
        transacoes[i].rec_espera = -1;
        transacoes[i].abortada = 0;
        transacoes[i].num_abortos = 0;
    }
}

void clearing_destruir(void) {
    for (int i = 0; i < MAX_RECURSOS; i++) {
        pthread_mutex_destroy(&recursos[i].mutex);
        pthread_cond_destroy(&recursos[i].cond);
    }
    pthread_mutex_destroy(&grafo_espera.mutex);
}

ResultadoTransacao clearing_executar(Ordem *compra, Ordem *venda, int id_iniciador) {
    int comprador = compra->id_trader;
    int vendedor = venda->id_trader;
    int id_acao = compra->id_acao;

    Transacao *t = &transacoes[id_iniciador];
    t->num_necessarios = 0;

    // O iniciador pede primeiro os seus recursos e depois os da contraparte
    if (id_iniciador == comprador) {
        adicionar_recurso(t, REC_DINHEIRO(comprador));
        adicionar_recurso(t, REC_ACOES(comprador, id_acao));
        adicionar_recurso(t, REC_ACOES(vendedor, id_acao));
        adicionar_recurso(t, REC_DINHEIRO(vendedor));
    } else {
        adicionar_recurso(t, REC_ACOES(vendedor, id_acao));
        adicionar_recurso(t, REC_DINHEIRO(vendedor));
        adicionar_recurso(t, REC_DINHEIRO(comprador));
        adicionar_recurso(t, REC_ACOES(comprador, id_acao));
    }

    if (!adquirir_todos(t)) {
        // O ROLLBACK e registado pela supervisora (supervisor.c).
        // So notifica a ordem do iniciador (vitima); a contraparte fica pendente
        Ordem *ordem_inic = (comprador == id_iniciador) ? compra : venda;
        ordem_notificar(ordem_inic, RES_ABORTADA);
        return RES_ABORTADA;
    }

    // Todos os recursos adquiridos: executa a liquidacao
    int qtd = (compra->quantidade < venda->quantidade) ? compra->quantidade : venda->quantidade;
    Dinheiro valor_total = venda->preco * qtd;

    contas_liquidar_dinheiro(comprador, vendedor, valor_total);
    contas_liquidar_acoes(vendedor, comprador, id_acao, qtd);

    // Liberta os recursos ANTES de chamar ordem_notificar (respeita ordem 2 -> 1)
    libertar_obtidos(t);

    ordem_notificar(compra, RES_EXECUTADA);
    ordem_notificar(venda, RES_EXECUTADA);

    char msg[128];
    snprintf(msg, sizeof(msg), "Troca concluida: %d acoes (%d) entre T%d e T%d",
             qtd, id_acao, vendedor, comprador);
    log_evento(LOG_TRANSACAO_OK, id_iniciador, msg);

    return RES_EXECUTADA;
}

ResultadoTransacao clearing_executar_ciclo(Ordem *ordens[N_ORDENS_CICLO], int id_iniciador) {
    Transacao *t = &transacoes[id_iniciador];
    t->num_necessarios = 0;

    // Adiciona primeiro os recursos do iniciador
    for (int i = 0; i < N_ORDENS_CICLO; i++) {
        if (ordens[i]->id_trader == id_iniciador) {
            adicionar_recurso(t, REC_DINHEIRO(ordens[i]->id_trader));
            adicionar_recurso(t, REC_ACOES(ordens[i]->id_trader, ordens[i]->id_acao));
        }
    }
    // Adiciona os recursos dos restantes participantes do ciclo
    for (int i = 0; i < N_ORDENS_CICLO; i++) {
        if (ordens[i]->id_trader != id_iniciador) {
            adicionar_recurso(t, REC_DINHEIRO(ordens[i]->id_trader));
            adicionar_recurso(t, REC_ACOES(ordens[i]->id_trader, ordens[i]->id_acao));
        }
    }
    // Acoes que cada participante RECEBE (conta do destino, acao da perna i).
    // Maximo de 9 recursos: exige MAX_REC_TRANS >= 9 no bolsa.h.
    for (int i = 0; i < N_ORDENS_CICLO; i++) {
        int prox = (i + 1) % N_ORDENS_CICLO;
        adicionar_recurso(t, REC_ACOES(ordens[prox]->id_trader, ordens[i]->id_acao));
    }

    if (!adquirir_todos(t)) {
        // O ROLLBACK e registado pela supervisora (supervisor.c).
        for (int i = 0; i < N_ORDENS_CICLO; i++) {
            if (ordens[i]->id_trader == id_iniciador) {
                ordem_notificar(ordens[i], RES_ABORTADA);
                break;
            }
        }
        return RES_ABORTADA;
    }

    // Cada participante i entrega acoes ao participante (i + 1) % 3
    for (int i = 0; i < N_ORDENS_CICLO; i++) {
        int prox = (i + 1) % N_ORDENS_CICLO;
        int orig = ordens[i]->id_trader;
        int dest = ordens[prox]->id_trader;
        int qtd = ordens[i]->quantidade;
        Dinheiro valor = ordens[i]->preco * qtd;

        contas_liquidar_acoes(orig, dest, ordens[i]->id_acao, qtd);
        contas_liquidar_dinheiro(dest, orig, valor);
    }

    libertar_obtidos(t);

    for (int i = 0; i < N_ORDENS_CICLO; i++) {
        ordem_notificar(ordens[i], RES_EXECUTADA);
    }
    log_evento(LOG_TRANSACAO_OK, id_iniciador, "Transacao multilateral concluida");

    return RES_EXECUTADA;
}

void clearing_acordar_todos(void) {
    for (int i = 0; i < MAX_RECURSOS; i++) {
        pthread_mutex_lock(&recursos[i].mutex);
        pthread_cond_broadcast(&recursos[i].cond);
        pthread_mutex_unlock(&recursos[i].mutex);
    }
}