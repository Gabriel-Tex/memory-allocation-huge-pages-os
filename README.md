# Simulador de alocação de memória

Projeto em C17 para Linux. A base de compilação, `init`, First/Best/Worst/Next Fit,
liberação por ID ou endereço, mapa lógico e estatísticas estão implementados
no núcleo em `src/core/`.
`defrag end`, `defrag init` e `defrag opt` calculam posições e custos no núcleo;
`session_compact` move os bytes ativos na região mapeada e publica o novo estado.
Os testes diretos da sessão conferem conteúdo após as três opções, inclusive
quando origem e destino se sobrepõem.
O parser aceita os sete comandos do enunciado e valida roteiros inteiros antes
da execução. `session_execute` despacha comandos tipados à sessão e devolve
status, linha e resultados das operações ou consultas. A CLI interativa aceita
`init`, `alloc`, `freeid`, `freeaddr`, `show`, `stats` e `defrag` até EOF; erros de
comando não encerram a sessão.
`run ARQUIVO` aceita a mesma sintaxe e executa `show` e `stats`; comentários e
linhas em branco são ignorados. O arquivo inteiro é validado antes do primeiro
comando. Erros de operação incluem o número da linha e não impedem os passos
seguintes. Arquivos devem estar em UTF-8.
O núcleo de navegação visual já conserva resultados e restaura IDs, ponteiro e
bytes ativos ao voltar. A interface de terminal será ligada nas próximas
histórias.
O renderizador visual já mostra mapa proporcional, escala, ponteiro,
estatísticas e eventos; o controle pelo teclado será integrado na US-21.

As regiões de dados normal e HugeTLB estão disponíveis em
`src/platform/page_region.[ch]`. Ambas usam `mmap` e limitam acessos ao tamanho
lógico. A normal solicita ausência de THP; a HugeTLB exige páginas explícitas
de 2 MiB e falha sem trocar de modo quando não há reserva. Consulte
`HugePages_Total`, `HugePages_Free` e `Hugepagesize` em `/proc/meminfo` antes de
testar o modo HugeTLB. A reserva do pool é uma preparação externa. A sessão em
`src/app/session.[ch]` integra os mapeamentos às operações: cada bloco alocado
recebe bytes reais determinísticos; leitura de bloco liberado é rejeitada.
`init` prepara estado e região novos antes de substituir os antigos. `make test`
executa a comparação entre modos quando há páginas HugeTLB disponíveis; sem
pool, registra a indisponibilidade sem fabricar resultado.

```sh
make
make test
./build/memory_sim --help
./build/memory_sim cli
./build/memory_sim --pages normal cli
./build/memory_sim run caminho/do/roteiro.cmd
./build/memory_sim --pages huge run caminho/do/roteiro.cmd
make clean
```

`CC`, `CPPFLAGS`, `CFLAGS`, `LDFLAGS` e `LDLIBS` podem ser ajustados na chamada
do Make. O alvo `test` verifica a entrada mínima e exercita `init`, as quatro
políticas de alocação, liberação e consultas por testes diretos em C, incluindo
falhas de alocação simuladas.
