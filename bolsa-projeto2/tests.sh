#!/usr/bin/env bash
# Corre cada cenário N vezes e mostra uma tabela. Uso: ./tests.sh [N]
# Contagens: somas das N execuções, tiradas do log de cada uma.
cd "$(dirname "$0")" || exit 1
N=${1:-10}
log=$(mktemp) || exit 1
trap 'rm -f "$log"' EXIT
falhas=0

[ -x ./bolsa ] || { echo "falta o ./bolsa, corre make"; exit 1; }

printf '%-26s %8s %8s %8s %9s %9s\n' "cenario (opcoes)" passou trocas esperas deadlocks rollbacks

for opcoes in "-x" "-x -f" "-m" "-m -f" "-d 2" "-d 2 -f" "-d 2 -t 100 -c 1 -a 1"; do
    ok=0 trocas=0 esperas=0 deadlocks=0 rollbacks=0
    for _ in $(seq "$N"); do
        # shellcheck disable=SC2086
        ./bolsa $opcoes -l "$log" >/dev/null 2>&1 && ok=$((ok + 1))
        trocas=$((trocas + $(grep -c '| TRANSACAO_OK |' "$log")))
        esperas=$((esperas + $(grep -c '| BLOQUEIO_TEMP |.*Clearing House' "$log")))
        deadlocks=$((deadlocks + $(grep -c '| DEADLOCK_DETETADO |' "$log")))
        rollbacks=$((rollbacks + $(grep -c '| ROLLBACK |' "$log")))
    done
    printf '%-26s %8s %8d %8d %9d %9d\n' "$opcoes" "$ok/$N" "$trocas" "$esperas" "$deadlocks" "$rollbacks"
    [ "$ok" -eq "$N" ] || falhas=1
done

if [ -x ./teste_deadlock ]; then
    ./teste_deadlock || falhas=1
    rm -f teste_deadlock.log
fi
exit $falhas
