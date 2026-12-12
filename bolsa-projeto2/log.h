#ifndef LOG_H
#define LOG_H

#define ID_SUPERVISOR   (-1)    // id usado pela supervisora nos logs

typedef enum {
    LOG_TRANSACAO_OK,
    LOG_ORDEM_REJEITADA,
    LOG_BLOQUEIO_TEMP,
    LOG_DEADLOCK_DETETADO,
    LOG_ROLLBACK,
    LOG_INFO
} TipoLog;

extern const char *const log_nomes[];

int log_init(const char *caminho);
void log_evento(TipoLog tipo, int id_thread, const char *mensagem);
void log_fechar(void);

#endif