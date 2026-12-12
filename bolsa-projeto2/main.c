#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "clearing.h"
#include "contas.h"
#include "log.h"
#include "mercado.h"
#include "trader.h"

Conta     contas[MAX_TRADERS];
Acao      acoes[MAX_ACOES];
Recurso   recursos[MAX_RECURSOS];
Transacao transacoes[MAX_TRADERS];
Grafo     grafo_espera;
Estatisticas estatisticas[MAX_TRADERS];

atomic_int a_terminar = 0;

int n_traders       = 20;
int n_acoes         = 3;
int n_corretoras    = 2;
int duracao_seg     = 10;
int periodo_sup_ms  = 20;
int modo_ordem_fixa = 0;
int modo_cruzado    = 0;
int modo_multi      = 0;
int atraso_aquisicao_ms = 0;
int tempo_liquidacao_ms = 1;
unsigned int semente = 42;

static const char *ficheiro_log = "bolsa.log";


static void mostrar_uso(const char *prog)
{
    fprintf(stderr, "Uso: %s [opções]\n", prog);
    fprintf(stderr, "  -t N   número de traders (1 a %d)\n", MAX_TRADERS);
    fprintf(stderr, "  -a N   número de ações (1 a %d)\n", MAX_ACOES);
    fprintf(stderr, "  -c N   número de corretoras (1 a %d)\n", MAX_CORRETORAS);
    fprintf(stderr, "  -d S   duração em segundos\n");
    fprintf(stderr, "  -s N   semente dos números aleatórios\n");
    fprintf(stderr, "  -p MS  período da supervisora (por omissão 20)\n");
    fprintf(stderr, "  -L MS  tempo de liquidação na Clearing House (0 a 1000, por omissão 1)\n");
    fprintf(stderr, "  -f     modo com ordem fixa\n");
    fprintf(stderr, "  -x     cenário da fase 3: 2 traders com ordens cruzadas (deadlock forçado)\n");
    fprintf(stderr, "  -m     transação multilateral: 3 traders em espera circular\n");
    fprintf(stderr, "  -l F   ficheiro de log\n");
    fprintf(stderr, "  -h     esta ajuda\n");
}


static int ler_numero(const char *texto, int min, int max, int *destino)
{
    char *fim;
    long valor = strtol(texto, &fim, 10);

    if (fim == texto || *fim != '\0' || valor < min || valor > max) {
        fprintf(stderr, "Valor inválido: %s\n", texto);
        return -1;
    }
    *destino = (int)valor;
    return 0;
}


static int ler_parametros(int argc, char *argv[])
{
    int opcao;
    int valor;

    while ((opcao = getopt(argc, argv, "t:a:c:d:s:p:L:fxml:h")) != -1) {
        int erro = 0;

        switch (opcao) {
        case 't': erro = ler_numero(optarg, 1, MAX_TRADERS, &n_traders); break;
        case 'a': erro = ler_numero(optarg, 1, MAX_ACOES, &n_acoes); break;
        case 'c': erro = ler_numero(optarg, 1, MAX_CORRETORAS, &n_corretoras); break;
        case 'd': erro = ler_numero(optarg, 1, INT_MAX, &duracao_seg); break;
        case 'p': erro = ler_numero(optarg, 1, INT_MAX, &periodo_sup_ms); break;
        case 'L': erro = ler_numero(optarg, 0, 1000, &tempo_liquidacao_ms); break;
        case 's':
            erro = ler_numero(optarg, 0, INT_MAX, &valor);
            if (!erro)
                semente = (unsigned int)valor;
            break;
        case 'f': modo_ordem_fixa = 1; break;
        case 'x': modo_cruzado = 1; break;
        case 'm': modo_multi = 1; break;
        case 'l': ficheiro_log = optarg; break;
        default:  return -1;
        }

        if (erro)
            return -1;
    }
    if (modo_cruzado && modo_multi) {
        fprintf(stderr, "As opções -x e -m não se podem juntar\n");
        return -1;
    }
    return 0;
}


static int inicializar(void)
{
    char mensagem[128];

    // Inicia o log primeiro para os outros módulos já poderem escrever
    if (log_init(ficheiro_log) != 0)
        return -1;
    contas_init(n_traders, n_acoes);
    mercado_init(n_acoes);
    clearing_init(n_traders, n_acoes);
    if (modo_cruzado || modo_multi)
        trader_cenario_preparar();

    snprintf(mensagem, sizeof(mensagem),
             "simulação a começar: %d traders, %d ações, %d corretoras, %d s",
             n_traders, n_acoes, n_corretoras, duracao_seg);
    log_evento(LOG_INFO, ID_SUPERVISOR, mensagem);
    return 0;
}


static int lancar_threads(pthread_t traders[], int ids[], pthread_t *supervisora)
{
    for (int i = 0; i < n_traders; i++) {
        // Passa o endereço no array para não partilhar a variável do ciclo
        ids[i] = i;
        void *(*corpo)(void *) = modo_cruzado ? trader_cruzado_thread
                               : modo_multi   ? trader_multi_thread
                               : trader_thread;

        if (pthread_create(&traders[i], NULL, corpo, &ids[i]) != 0) {
            fprintf(stderr, "Erro ao criar o trader %d\n", i);
            return -1;
        }
    }

    if (pthread_create(supervisora, NULL, supervisor_thread, NULL) != 0) {
        fprintf(stderr, "Erro ao criar a supervisora\n");
        return -1;
    }
    return 0;
}


static void parar_simulacao(void)
{
    atomic_store(&a_terminar, 1);
    mercado_acordar_todos();
    clearing_acordar_todos();
}


static void esperar_threads(pthread_t traders[], pthread_t supervisora)
{
    for (int i = 0; i < n_traders; i++)
        pthread_join(traders[i], NULL);

    pthread_join(supervisora, NULL);
}


// Aborta o processo se o deadlock não for resolvido a tempo
static void alarme_cruzado(int sinal)
{
    static const char texto[] = "Cenário forçado: TIMEOUT, o deadlock não foi resolvido\n";

    (void)sinal;
    if (write(STDERR_FILENO, texto, sizeof(texto) - 1) < 0)
        _exit(2);
    _exit(2);
}


// Nos cenários forçados os traders acabam sozinhos e só depois se pára a supervisora
static void executar_cenario_cruzado(pthread_t traders[], pthread_t supervisora)
{
    signal(SIGALRM, alarme_cruzado);
    alarm((unsigned int)duracao_seg);

    for (int i = 0; i < n_traders; i++)
        pthread_join(traders[i], NULL);
    alarm(0);

    atomic_store(&a_terminar, 1);
    pthread_join(supervisora, NULL);
}


static void limpar(void)
{
    clearing_destruir();
    mercado_destruir();
    contas_destruir();

    // Fecha o log em último para registar o fim da simulação
    log_evento(LOG_INFO, ID_SUPERVISOR, "simulação terminada");
    log_fechar();
}


// Os totais finais de dinheiro e ações têm de bater certo com os iniciais
static int verificar_totais(void)
{
    Dinheiro dinheiro = 0;
    int ok = 1;

    for (int i = 0; i < n_traders; i++) {
        dinheiro += contas[i].saldo_disp + contas[i].saldo_res;
        if (contas[i].saldo_res != 0)
            ok = 0;
    }
    if (dinheiro != SALDO_INICIAL * n_traders)
        ok = 0;

    for (int j = 0; j < n_acoes; j++) {
        long total = 0;
        for (int i = 0; i < n_traders; i++) {
            total += contas[i].acoes_disp[j] + contas[i].acoes_res[j];
            if (contas[i].acoes_res[j] != 0)
                ok = 0;
        }
        if (total != (long)ACOES_INICIAIS * n_traders)
            ok = 0;
    }

    printf("Verificação dos totais: %s\n", ok ? "OK" : "FALHOU");
    return ok;
}


// Todos têm de concluir a troca e sem ordem fixa tem de haver pelo menos um aborto
static int verificar_cenario(void)
{
    int abortos = 0;
    int ok = 1;

    for (int i = 0; i < n_traders; i++) {
        abortos += estatisticas[i].abortadas;
        if (estatisticas[i].executadas != 1)
            ok = 0;
    }

    if (modo_ordem_fixa ? abortos != 0 : abortos == 0)
        ok = 0;

    printf("Cenário %s (%s): %d aborto(s), %s\n",
           modo_multi ? "multilateral" : "cruzado",
           modo_ordem_fixa ? "ordem fixa" : "ordem livre", abortos,
           ok ? "OK" : "FALHOU");
    return ok;
}


static void mostrar_estatisticas(void)
{
    for (int i = 0; i < n_traders; i++) {
        printf("T%-3d corretora %d | executadas %d, rejeitadas/expiradas %d, "
               "abortadas %d | saldo %lld.%02lld | ações",
               i, contas[i].id_corretora,
               estatisticas[i].executadas, estatisticas[i].rejeitadas,
               estatisticas[i].abortadas,
               (long long)(contas[i].saldo_disp / 100),
               (long long)(contas[i].saldo_disp % 100));

        for (int j = 0; j < n_acoes; j++)
            printf(" %d", contas[i].acoes_disp[j]);
        printf("\n");
    }
}


int main(int argc, char *argv[])
{
    static pthread_t traders[MAX_TRADERS];
    static int ids[MAX_TRADERS];
    pthread_t supervisora;

    if (ler_parametros(argc, argv) != 0) {
        mostrar_uso(argv[0]);
        return 1;
    }

    if (modo_cruzado || modo_multi) {
        n_traders = modo_multi ? N_ORDENS_CICLO : 2;
        if (n_acoes < n_traders)
            n_acoes = n_traders;
        atraso_aquisicao_ms = 2;
    }

    if (inicializar() != 0)
        return 1;

    if (lancar_threads(traders, ids, &supervisora) != 0) {
        parar_simulacao();
        return 1;
    }

    if (modo_cruzado || modo_multi) {
        executar_cenario_cruzado(traders, supervisora);
    } else {
        sleep((unsigned int)duracao_seg);

        parar_simulacao();
        esperar_threads(traders, supervisora);
    }

    // Devolve as reservas de quem desistiu antes de verificar os totais
    if (modo_cruzado || modo_multi)
        trader_cenario_terminar();

    mostrar_estatisticas();
    int ok = verificar_totais();

    if (modo_cruzado || modo_multi)
        ok = verificar_cenario() && ok;
    limpar();

    return ok ? 0 : 1;
}