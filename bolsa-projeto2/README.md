# Bolsa: Trabalho Prático #2 de Sistemas Operativos

## Compilar

    make                  # ./bolsa
    make tsan             # ./bolsa_tsan (ThreadSanitizer)
    make teste_deadlock   # testes 8 e 10
    make testes N=30      # todos os cenários, 30 vezes cada, em tabela

## Executar

| Comando | Cenário |
|---|---|
| `./bolsa` | simulação normal (20 traders, 3 ações, 2 corretoras, 10 s) |
| `./bolsa -x` | ordens cruzadas entre 2 traders: deadlock forçado e resolvido |
| `./bolsa -x -f` | o mesmo com ordem fixa de recursos: sem deadlock |
| `./bolsa -m` | transação multilateral: espera circular entre 3 traders |
| `./bolsa -m -f` | o mesmo com ordem fixa: sem deadlock |

Opções: `-t` traders, `-a` ações, `-c` corretoras, `-d` segundos, `-s` semente,
`-p` período da supervisora (ms), `-l` ficheiro de log, `-h` ajuda.

## Decisões

- Ordem dos mutexes: ver o topo de `bolsa.h`.
- Vítima de um deadlock: o trader do ciclo com menos abortos anteriores (evita
  starvation) e, em caso de empate, com menos recursos obtidos.
- Livro de ordens: melhor preço e, ao mesmo preço, a ordem mais antiga. Uma ordem
  parcialmente executada mantém o seu lugar.
- Análise de mercado: preço atual contra a média móvel dos últimos negócios
  (em 30% dos casos a escolha é aleatória). O preço oscila até ±0,5%.

## Limitações

- **Na simulação normal não há disputa de recursos na Clearing House**, logo não há
  deadlocks. Cada trader tem uma única ordem ativa: quem inicia a troca está
  bloqueado nela e a contraparte sai do livro enquanto é negociada, por isso duas
  transações nunca partilham um trader. Os deadlocks só se demonstram com `-x`,
  `-m` e `teste_deadlock`, que constroem as ordens à mão e atrasam as aquisições.
- As transações multilaterais só existem no cenário `-m`; o livro de ordens faz
  apenas trocas bilaterais.
