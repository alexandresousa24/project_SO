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
| `./bolsa -t 100 -a 4 -c 4` | simulação com carga suficiente para haver deadlocks entre corretoras |
| `./bolsa -t 100 -a 4 -c 4 -f` | o mesmo com ordem fixa, sem deadlock |

As opções disponíveis são `-t` para traders, `-a` para ações, `-c` para corretoras, `-d` para segundos, `-s` para a semente, `-p` para o período da supervisora em milissegundos (por omissão 20), `-L` para o tempo de liquidação em milissegundos (0 a 1000, por omissão 1), `-l` para o ficheiro de log e `-h` para a ajuda.

## Decisões

- A ordem de fecho dos mutexes está explicada no topo de `bolsa.h`.
- Para escolher a vítima de um deadlock escolhemos o trader do ciclo com menos abortos anteriores para evitar starvation e, em caso de empate, o que tiver menos recursos obtidos.
- No livro de ordens tem prioridade o melhor preço e, ao mesmo preço, a ordem mais antiga. Se uma ordem for executada apenas em parte mantém o seu lugar.
- Cada corretora é um recurso da Clearing House, com índice `REC_CORRETORA(c)` a seguir aos das ações. Numa troca bilateral o iniciador pede os seus 2 recursos e a sua corretora, e depois os 2 da contraparte e a corretora dela, num total de até 6 recursos. Se os dois forem clientes da mesma corretora, ela só é pedida uma vez. A corretora vem depois dos recursos do trader porque, se fosse pedida em primeiro lugar, com uma só corretora a segunda transação ficava à espera sem ter nada obtido e não haveria posse e espera.
- Depois de obter todos os recursos, a transação espera `-L` milissegundos antes das transferências, o que simula a comunicação com as corretoras durante a liquidação. Durante essa espera não tem nenhum `pthread_mutex` fechado. Sem este tempo não há contenção na Clearing House.
- O período da supervisora passou de 200 para 20 ms. Cada deadlock prende duas corretoras até ser resolvido e os outros traders ficam em fila atrás delas, por isso com 200 ms o mercado quase para.
- Na análise de mercado comparamos o preço atual com a média móvel dos últimos negócios, sendo que em 30% dos casos a escolha é aleatória. O preço oscila até 0,5% para cima ou para baixo.

## Limitações

- Como cada trader tem apenas uma ordem ativa, duas transações nunca partilham um trader. Na simulação normal a disputa vem das corretoras: uma transação da corretora A com um cliente da B obtém A e espera por B, e outra no sentido inverso obtém B e espera por A. Com a configuração por omissão (20 traders e 2 corretoras) quase não há contenção e os deadlocks só aparecem com carga, por exemplo `-t 100 -a 4 -c 4`. Com `-f` os índices são ordenados e este ciclo nunca se fecha.
- A supervisora resolve no máximo um ciclo por período. Com 150 ou mais traders sem `-f` aparecem deadlocks mais depressa do que ela os resolve (cerca de um por período) e o número de trocas cai muito.
- A transação multilateral (`-m`) não passa pelas corretoras: seriam 12 recursos, acima de `MAX_REC_TRANS`.
- Na simulação normal tanto a supervisora como o `negociar` registam `ROLLBACK`, por isso há cerca de 2 rollbacks por deadlock. Os aborts das transações que ainda estão em fila na Clearing House quando a simulação termina também ficam registados como `ROLLBACK`.
- As transações multilaterais só acontecem no cenário `-m`, já que o livro de ordens apenas faz trocas bilaterais.