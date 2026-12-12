/* log.c — cada linha: AAAA-MM-DD HH:MM:SS.mmm | T<id> | EVENTO | mensagem */
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include "log.h"

const char *const log_nomes[] = {
    [LOG_TRANSACAO_OK]      = "TRANSACAO_OK",
    [LOG_ORDEM_REJEITADA]   = "ORDEM_REJEITADA",
    [LOG_BLOQUEIO_TEMP]     = "BLOQUEIO_TEMP",
    [LOG_DEADLOCK_DETETADO] = "DEADLOCK_DETETADO",
    [LOG_ROLLBACK]          = "ROLLBACK",
    [LOG_INFO]              = "INFO"
};

static FILE *ficheiro = NULL;
static pthread_mutex_t mutex_log = PTHREAD_MUTEX_INITIALIZER;


static void hora_atual(char *buf, size_t tamanho)
{
    struct timespec agora;
    struct tm local;
    char data[32];

    clock_gettime(CLOCK_REALTIME, &agora);

    /* localtime_r é segura com threads, localtime não. */
    localtime_r(&agora.tv_sec, &local);

    strftime(data, sizeof(data), "%Y-%m-%d %H:%M:%S", &local);
    snprintf(buf, tamanho, "%s.%03ld", data, agora.tv_nsec / 1000000);
}


int log_init(const char *caminho)
{
    ficheiro = fopen(caminho, "w");
    if (ficheiro == NULL) {
        perror("log_init");
        return -1;
    }
    return 0;
}


void log_evento(TipoLog tipo, int id_thread, const char *mensagem)
{
    char hora[64];

    if (ficheiro == NULL)
        return;

    /* Fora do mutex, para a secção crítica ser curta. */
    hora_atual(hora, sizeof(hora));

    pthread_mutex_lock(&mutex_log);

    fprintf(ficheiro, "%s | T%d | %s | %s\n",
            hora, id_thread, log_nomes[tipo], mensagem);
    fflush(ficheiro);

    pthread_mutex_unlock(&mutex_log);
}


void log_fechar(void)
{
    if (ficheiro != NULL) {
        fclose(ficheiro);
        ficheiro = NULL;
    }
}
