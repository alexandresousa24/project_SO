/*
 * teste_log.c — brinquedo para testar o log.c sozinho (Pessoa A)
 *
 * Compilar e correr:
 *   gcc -std=c11 -Wall -Wextra -pthread -D_POSIX_C_SOURCE=200809L teste_log.c log.c -o teste_log
 *   ./teste_log
 *   wc -l teste.log      -> tem de dar 4000
 *   grep -vE '^[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9:]{8}\.[0-9]{3} \|' teste.log | head
 *                        -> não pode imprimir nada
 */
#include <stdio.h>
#include "bolsa.h"

#define N_THREADS 4
#define N_LINHAS  1000

/* ------------------------------------------------------------------
 * escrever_muito: função de cada thread do teste.
 * ------------------------------------------------------------------ */
static void *escrever_muito(void *arg)
{
    int id = *(int *)arg;
    char mensagem[32];

    /* Muitas escritas seguidas, para as threads competirem pelo log. */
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

    /* Cada thread recebe o endereço do seu próprio id. */
    for (int i = 0; i < N_THREADS; i++) {
        ids[i] = i;
        if (pthread_create(&threads[i], NULL, escrever_muito, &ids[i]) != 0) {
            fprintf(stderr, "Erro ao criar a thread %d\n", i);
            return 1;
        }
    }

    /* Espera que todas acabem antes de fechar o ficheiro. */
    for (int i = 0; i < N_THREADS; i++)
        pthread_join(threads[i], NULL);

    log_fechar();
    return 0;
}
