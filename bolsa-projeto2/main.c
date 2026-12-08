/*
 * main.c — arranque e fim da simulação (Pessoa A)
 *
 * Funções marcadas FASE 2 ficam para depois.
 */
#include <limits.h>   /* INT_MAX */
#include <stdio.h>
#include <stdlib.h>   /* strtol */
#include <unistd.h>   /* getopt, sleep */
#include "bolsa.h"

/* Estado global (declarado como extern em bolsa.h) */
Conta     contas[MAX_TRADERS];
Acao      acoes[MAX_ACOES];
Recurso   recursos[MAX_RECURSOS];
Transacao transacoes[MAX_TRADERS];
Grafo     grafo_espera;

atomic_int a_terminar = 0;

/* Parâmetros da simulação, já com os valores por defeito,
 * para ./bolsa correr sem opções. */
int n_traders       = 20;
int n_acoes         = 3;
int n_corretoras    = 2;
int duracao_seg     = 10;
int periodo_sup_ms  = 200;
int modo_ordem_fixa = 0;
unsigned int semente = 42;

static const char *ficheiro_log = "bolsa.log";


/* ------------------------------------------------------------------
 * mostrar_uso: explica em stderr como se usa o programa.
 * ------------------------------------------------------------------ */
static void mostrar_uso(const char *prog)
{
    fprintf(stderr, "Uso: %s [opções]\n", prog);
    fprintf(stderr, "  -t N   número de traders (1 a %d)\n", MAX_TRADERS);
    fprintf(stderr, "  -a N   número de ações (1 a %d)\n", MAX_ACOES);
    fprintf(stderr, "  -c N   número de corretoras (1 a %d)\n", MAX_CORRETORAS);
    fprintf(stderr, "  -d S   duração em segundos\n");
    fprintf(stderr, "  -s N   semente dos números aleatórios\n");
    fprintf(stderr, "  -p MS  período da supervisora\n");
    fprintf(stderr, "  -f     modo com ordem fixa\n");
    fprintf(stderr, "  -l F   ficheiro de log\n");
    fprintf(stderr, "  -h     esta ajuda\n");
}


/* ------------------------------------------------------------------
 * ler_numero: converte texto num número entre min e max.
 * Devolve 0 se está tudo bem, -1 se o texto for inválido.
 * ------------------------------------------------------------------ */
static int ler_numero(const char *texto, int min, int max, int *destino)
{
    char *fim;
    long valor = strtol(texto, &fim, 10);

    /* fim aponta para o primeiro caracter que não é número:
     * tem de ser o fim do texto (ao contrário do atoi, deteta "12abc"). */
    if (fim == texto || *fim != '\0' || valor < min || valor > max) {
        fprintf(stderr, "Valor inválido: %s\n", texto);
        return -1;
    }
    *destino = (int)valor;
    return 0;
}


/* ------------------------------------------------------------------
 * ler_parametros: lê as opções da linha de comandos.
 * Devolve 0 se está tudo bem, -1 se houver erro.
 * ------------------------------------------------------------------ */
static int ler_parametros(int argc, char *argv[])
{
    int opcao;
    int valor;

    /* Uma letra seguida de ':' espera um valor, que fica em optarg. */
    while ((opcao = getopt(argc, argv, "t:a:c:d:s:p:fl:h")) != -1) {
        int erro = 0;

        switch (opcao) {
        case 't': erro = ler_numero(optarg, 1, MAX_TRADERS, &n_traders); break;
        case 'a': erro = ler_numero(optarg, 1, MAX_ACOES, &n_acoes); break;
        case 'c': erro = ler_numero(optarg, 1, MAX_CORRETORAS, &n_corretoras); break;
        case 'd': erro = ler_numero(optarg, 1, INT_MAX, &duracao_seg); break;
        case 'p': erro = ler_numero(optarg, 1, INT_MAX, &periodo_sup_ms); break;
        case 's':
            erro = ler_numero(optarg, 0, INT_MAX, &valor);
            if (!erro)
                semente = (unsigned int)valor;
            break;
        case 'f': modo_ordem_fixa = 1; break;
        case 'l': ficheiro_log = optarg; break;
        default:  return -1;   /* 'h' ou opção desconhecida */
        }

        if (erro)
            return -1;
    }
    return 0;
}


/* ------------------------------------------------------------------
 * inicializar: prepara tudo antes de lançar threads.
 * ------------------------------------------------------------------ */
static void inicializar(void)
{
    char mensagem[128];

    /* O log é o primeiro, para os outros já poderem escrever. */
    log_init(ficheiro_log);
    contas_init(n_traders, n_acoes);
    mercado_init(n_acoes);
    clearing_init(n_traders, n_acoes);

    snprintf(mensagem, sizeof(mensagem),
             "simulação a começar: %d traders, %d ações, %d corretoras, %d s",
             n_traders, n_acoes, n_corretoras, duracao_seg);
    log_evento(LOG_INFO, ID_SUPERVISOR, mensagem);
}


/* ------------------------------------------------------------------
 * lancar_threads: cria os traders e a supervisora.
 * ------------------------------------------------------------------ */
static int lancar_threads(pthread_t traders[], int ids[], pthread_t *supervisora)
{
    for (int i = 0; i < n_traders; i++) {
        /* Cada thread recebe o endereço do SEU id (nunca &i, que muda). */
        ids[i] = i;
        if (pthread_create(&traders[i], NULL, trader_thread, &ids[i]) != 0) {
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


/* ------------------------------------------------------------------
 * parar_simulacao: avisa todas as threads para terminarem.
 * ------------------------------------------------------------------ */
static void parar_simulacao(void)
{
    atomic_store(&a_terminar, 1);

    /* Acorda quem esteja à espera, para ninguém ficar a dormir. */
    mercado_acordar_todos();
    clearing_acordar_todos();
}


/* ------------------------------------------------------------------
 * esperar_threads: join de todas as threads.
 * ------------------------------------------------------------------ */
static void esperar_threads(pthread_t traders[], pthread_t supervisora)
{
    for (int i = 0; i < n_traders; i++)
        pthread_join(traders[i], NULL);

    pthread_join(supervisora, NULL);
}


/* ------------------------------------------------------------------
 * limpar: destrói tudo pela ordem inversa da criação.
 * ------------------------------------------------------------------ */
static void limpar(void)
{
    clearing_destruir();
    mercado_destruir();
    contas_destruir();

    /* O log fecha em último, para ainda poder escrever. */
    log_evento(LOG_INFO, ID_SUPERVISOR, "simulação terminada");
    log_fechar();
}


/* FASE 2: compara os totais finais com os iniciais. */
static int verificar_totais(void)
{
    return 1;
}

/* FASE 2: mostra executadas / rejeitadas / abortadas de cada trader. */
static void mostrar_estatisticas(void)
{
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

    inicializar();

    if (lancar_threads(traders, ids, &supervisora) != 0) {
        parar_simulacao();
        return 1;
    }

    /* A simulação corre enquanto o main dorme. */
    sleep((unsigned int)duracao_seg);

    parar_simulacao();
    esperar_threads(traders, supervisora);

    mostrar_estatisticas();
    int ok = verificar_totais();
    limpar();

    return ok ? 0 : 1;
}
