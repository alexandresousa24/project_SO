# Trabalho Prático 2 de Sistemas Operativos

## Compilar

    make                  # compila o executável bolsa
    make tsan             # compila com ThreadSanitizer
    make teste_deadlock   # compila os testes 8 e 10
    make testes N=30      # corre todos os cenários 30 vezes

## Executar

| Comando | Cenário |
|---|---|
| `./bolsa` | simulação normal com 20 traders, 3 ações, 2 corretoras e 10 segundos |
| `./bolsa -x` | ordens cruzadas entre 2 traders para forçar e resolver deadlock |
| `./bolsa -x -f` | o mesmo com ordem fixa de recursos, sem deadlock |
| `./bolsa -m` | transação multilateral com espera circular entre 3 traders |
| `./bolsa -m -f` | o mesmo com ordem fixa, sem deadlock |

As opções disponíveis são `-t` para traders, `-a` para ações, `-c` para corretoras, `-d` para segundos, `-s` para a semente, `-p` para o período da supervisora em milissegundos, `-l` para o ficheiro de log e `-h` para a ajuda.

## Decisões

- A ordem de fecho dos mutexes está explicada no topo de `bolsa.h`.
- Para escolher a vítima de um deadlock escolhemos o trader do ciclo com menos abortos anteriores para evitar starvation e, em caso de empate, o que tiver menos recursos obtidos.
- No livro de ordens tem prioridade o melhor preço e, ao mesmo preço, a ordem mais antiga. Se uma ordem for executada apenas em parte mantém o seu lugar.
- Na análise de mercado comparamos o preço atual com a média móvel dos últimos negócios, sendo que em 30% dos casos a escolha é aleatória. O preço oscila até 0,5% para cima ou para baixo.

## Limitações

- Na simulação normal não há disputa de recursos na Clearing House e por isso não ocorrem deadlocks. Como cada trader tem apenas uma ordem ativa, quem inicia a troca fica bloqueado nela e a contraparte sai do livro enquanto é negociada, fazendo com que duas transações nunca partilhem um trader. Os deadlocks só aparecem com as opções `-x`, `-m` e no `teste_deadlock`, onde as ordens são construídas à mão com atraso na aquisição dos recursos.
- As transações multilaterais só acontecem no cenário `-m`, já que o livro de ordens apenas faz trocas bilaterais.