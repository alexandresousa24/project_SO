/* log.h — registo de auditoria (Alexandre). Mutex de nivel 5. */
#ifndef LOG_H
#define LOG_H

#define ID_SUPERVISOR   (-1)    // id_thread nos logs da supervisora

typedef enum {
    LOG_TRANSACAO_OK,
    LOG_ORDEM_REJEITADA,
    LOG_BLOQUEIO_TEMP,
    LOG_DEADLOCK_DETETADO,
    LOG_ROLLBACK,
    LOG_INFO                // mensagens gerais (arranque, fim, traders)
} TipoLog;

extern const char *const log_nomes[];

int log_init(const char *caminho);      // 0 = ok, -1 = nao abriu o ficheiro
void log_evento(TipoLog tipo, int id_thread, const char *mensagem);
void log_fechar(void);

#endif
