/*
 * log.c — registo de auditoria (Pessoa A)
 *
 * Formato de cada linha (tem de bater com o grep de teste):
 *   2026-12-08 17:05:12.042 | T3 | TRANSACAO_OK | detalhes...
 */
#define _POSIX_C_SOURCE 200809L  /* para clock_gettime e localtime_r */

#include <stdio.h>    /* FILE, fopen, fprintf, fflush, snprintf, perror */
#include <time.h>     /* clock_gettime, localtime_r, strftime */
#include "bolsa.h"

/* Texto de cada tipo de evento, pela mesma ordem do enum TipoLog. */
const char *const log_nomes[] = {
    [LOG_TRANSACAO_OK]      = "TRANSACAO_OK",
    [LOG_ORDEM_REJEITADA]   = "ORDEM_REJEITADA",
    [LOG_BLOQUEIO_TEMP]     = "BLOQUEIO_TEMP",
    [LOG_DEADLOCK_DETETADO] = "DEADLOCK_DETETADO",
    [LOG_ROLLBACK]          = "ROLLBACK",
    [LOG_INFO]              = "INFO"
};

static FILE *ficheiro = NULL;
/* Garante que só uma thread de cada vez escreve no ficheiro (nível 5). */
static pthread_mutex_t mutex_log = PTHREAD_MUTEX_INITIALIZER;


/* ------------------------------------------------------------------
 * hora_atual: escreve em buf a hora atual com milissegundos.
 * ------------------------------------------------------------------ */
static void hora_atual(char *buf, size_t tamanho)
{
    struct timespec agora;
    struct tm local;
    char data[32];

    /* Lê o relógio: tv_sec são os segundos, tv_nsec os nanossegundos. */
    clock_gettime(CLOCK_REALTIME, &agora);

    /* Converte os segundos para data e hora locais.
     * localtime_r é segura com threads (localtime não é). */
    localtime_r(&agora.tv_sec, &local);

    /* Formata como "AAAA-MM-DD HH:MM:SS". */
    strftime(data, sizeof(data), "%Y-%m-%d %H:%M:%S", &local);

    /* Junta os milissegundos, sempre com 3 dígitos. */
    snprintf(buf, tamanho, "%s.%03ld", data, agora.tv_nsec / 1000000);
}


/* ------------------------------------------------------------------
 * log_init: abre o ficheiro de log (apaga o conteúdo anterior).
 * Chamada no main, antes de criar as threads.
 * ------------------------------------------------------------------ */
void log_init(const char *caminho)
{
    ficheiro = fopen(caminho, "w");
    if (ficheiro == NULL)
        perror("log_init");  /* mostra o motivo; o programa fica sem log */
}


/* ------------------------------------------------------------------
 * log_evento: escreve UMA linha inteira. Várias threads chamam-na
 * ao mesmo tempo, por isso a escrita é feita com o mutex fechado.
 * ------------------------------------------------------------------ */
void log_evento(TipoLog tipo, int id_thread, const char *mensagem)
{
    char hora[64];

    /* Sem ficheiro aberto não há onde escrever. */
    if (ficheiro == NULL)
        return;

    /* A hora é calculada fora do mutex, para a secção crítica ser curta. */
    hora_atual(hora, sizeof(hora));

    pthread_mutex_lock(&mutex_log);

    fprintf(ficheiro, "%s | T%d | %s | %s\n",
            hora, id_thread, log_nomes[tipo], mensagem);

    /* Passa já a linha para o disco, caso o programa termine a meio. */
    fflush(ficheiro);

    pthread_mutex_unlock(&mutex_log);
}


/* ------------------------------------------------------------------
 * log_fechar: chamada no fim do main, depois de todos os join.
 * ------------------------------------------------------------------ */
void log_fechar(void)
{
    if (ficheiro != NULL) {
        fclose(ficheiro);
        ficheiro = NULL;  /* evita escrever num ficheiro já fechado */
    }
}
