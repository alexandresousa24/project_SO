#include <pthread.h>
#include <stdio.h>
#include "log.h"

#define N_THREADS 4
#define N_LINHAS  1000


static void *escrever_muito(void *arg)
{
    int id = *(int *)arg;
    char mensagem[32];

    for (int k = 0; k < N_LINHAS; k++) {
        snprintf(mensagem, sizeof(mensagem), "linha %d", k);
        log_evento(LOG_INFO, id, mensagem);
    }
    return NULL;
}

int main(void)
{
    pthread_t threads[N_THREADS];
    int ids[N_THREADS];

    log_init("teste.log");

    for (int i = 0; i < N_THREADS; i++) {
        ids[i] = i;
        if (pthread_create(&threads[i], NULL, escrever_muito, &ids[i]) != 0) {
            fprintf(stderr, "Erro ao criar a thread %d\n", i);
            return 1;
        }
    }

    for (int i = 0; i < N_THREADS; i++)
        pthread_join(threads[i], NULL);

    log_fechar();
    return 0;
}