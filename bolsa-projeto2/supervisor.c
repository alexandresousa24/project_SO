#define _POSIX_C_SOURCE 200809L
#include "bolsa.h"
#include <time.h>

// Pausa a thread durante os milissegundos indicados sem gastar CPU
static void dormir_ms(int ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

// Segue a cadeia de esperas no grafo (grau de saida <= 1) para detetar ciclos
static int encontrar_ciclo(const int dono_de[MAX_RECURSOS],
                           const int espera_de[MAX_TRADERS],
                           int num_traders,
                           int ciclo[MAX_TRADERS],
                           int *tam_ciclo) {
    for (int inicio = 0; inicio < num_traders; inicio++) {
        if (espera_de[inicio] == -1) {
            continue;
        }

        int visitado[MAX_TRADERS] = {0};
        int caminho[MAX_TRADERS];
        int passos = 0;
        int atual = inicio;

        // Nao ha limite em "passos": o vetor visitado garante a terminacao,
        // pois ao fim de num_traders nos distintos o proximo e forcosamente repetido.
        // (Um limite passos < num_traders deixava de detetar ciclos que
        // envolvem todos os traders, p.ex. o deadlock bilateral com 2 traders.)
        while (atual >= 0 && atual < num_traders) {
            if (visitado[atual]) {
                int k = 0;
                while (k < passos && caminho[k] != atual) {
                    k++;
                }
                *tam_ciclo = 0;
                for (int i = k; i < passos; i++) {
                    ciclo[(*tam_ciclo)++] = caminho[i];
                }
                return 1;
            }

            visitado[atual] = 1;
            caminho[passos++] = atual;

            int rec = espera_de[atual];
            if (rec < 0 || rec >= MAX_RECURSOS) {
                break;
            }
            atual = dono_de[rec];
        }
    }
    return 0;
}

// Escolhe a vitima com menos recursos obtidos (desempate: menos abortos anteriores)
static int escolher_vitima(const int ciclo[MAX_TRADERS],
                           int tam_ciclo,
                           const int obt[MAX_TRADERS],
                           const int abortos[MAX_TRADERS]) {
    int vitima = ciclo[0];

    for (int i = 1; i < tam_ciclo; i++) {
        int cand = ciclo[i];
        if (obt[cand] < obt[vitima] ||
           (obt[cand] == obt[vitima] && abortos[cand] < abortos[vitima])) {
            vitima = cand;
        }
    }
    return vitima;
}

// Marca a vitima como abortada sob o mutex do recurso (Nivel 2) e acorda-a
static void abortar_vitima(int vitima, int rec) {
    if (rec < 0 || rec >= MAX_RECURSOS) {
        return;
    }

    Recurso *r = &recursos[rec];
    Transacao *t = &transacoes[vitima];
    int abortou = 0;

    pthread_mutex_lock(&r->mutex);
    if (t->rec_espera == rec && !t->abortada) {
        t->abortada = 1;
        t->num_abortos++;
        pthread_cond_broadcast(&r->cond);
        abortou = 1;
    }
    pthread_mutex_unlock(&r->mutex);

    if (abortou) {
        char msg[128];
        snprintf(msg, sizeof(msg), "Rollback forcado na transacao do T%d (recurso %d)", vitima, rec);
        log_evento(LOG_ROLLBACK, ID_SUPERVISOR, msg);
    }
}

void *supervisor_thread(void *arg) {
    int periodo_ms = (arg != NULL) ? *(int *)arg : periodo_sup_ms;
    if (periodo_ms <= 0) {
        periodo_ms = 50;
    }

    int dono_copia[MAX_RECURSOS];
    int espera_copia[MAX_TRADERS];
    int obt_copia[MAX_TRADERS];
    int abortos_copia[MAX_TRADERS];
    int ciclo[MAX_TRADERS];

    while (!atomic_load(&a_terminar)) {
        dormir_ms(periodo_ms);

        if (atomic_load(&a_terminar)) {
            break;
        }

        // Copia o estado do grafo (Nivel 3) e liberta antes de tocar em recursos (Nivel 2)
        pthread_mutex_lock(&grafo_espera.mutex);
        for (int i = 0; i < MAX_RECURSOS; i++) {
            dono_copia[i] = grafo_espera.dono_de[i];
        }
        for (int i = 0; i < n_traders; i++) {
            espera_copia[i] = grafo_espera.espera_de[i];
            obt_copia[i] = transacoes[i].num_obtidos;
            abortos_copia[i] = transacoes[i].num_abortos;
        }
        pthread_mutex_unlock(&grafo_espera.mutex);

        int tam_ciclo = 0;
        if (encontrar_ciclo(dono_copia, espera_copia, n_traders, ciclo, &tam_ciclo)) {
            int vitima = escolher_vitima(ciclo, tam_ciclo, obt_copia, abortos_copia);
            int rec_espera = espera_copia[vitima];

            char msg[128];
            snprintf(msg, sizeof(msg), "Deadlock detetado (%d traders no ciclo); vitima: T%d",
                     tam_ciclo, vitima);
            log_evento(LOG_DEADLOCK_DETETADO, ID_SUPERVISOR, msg);

            abortar_vitima(vitima, rec_espera);
        }
    }

    return NULL;
}