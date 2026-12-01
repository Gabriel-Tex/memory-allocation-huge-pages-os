# Simulador de alocação de memória

Requer Linux com `/proc/self/smaps`, compilador C17 e Make. Os testes usam
Python 3 da biblioteca padrão; o modo `visual` precisa de terminal interativo
com pelo menos 40 colunas e 16 linhas. A construção não precisa de bibliotecas
externas.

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
O modo `visual` requer terminal interativo. Ele mostra mapa proporcional,
escala, ponteiro, estatísticas, blocos e mudanças de cada passo; voltar restaura
IDs, ponteiro e bytes ativos. É possível iniciar com um arquivo ou abrir um
roteiro na própria tela.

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
`page_region_inspect` confere a região real em `/proc/self/smaps`: tamanho de
página do kernel e da MMU, além de `nh` no modo normal ou `ht` no HugeTLB.
Ausência de dados ou divergência bloqueia uma comparação de desempenho.

`./build/memory_sim bench` mede a mesma região do simulador nos dois modos:
212 MiB, três repetições de 5.000 passagens e escrita a cada 4 KiB. O relatório
inclui tempos, mediana, tamanho mapeado, página observada, integridade, kernel,
CPU e estado do pool. A carga e a ordem são fixas. Sem HugeTLB disponível,
mostra somente os tempos normais, explica a causa e sai com status 1. Para a
apresentação, prepare **externamente** pelo menos 106 páginas HugeTLB livres
de 2 MiB (212 MiB no total), confirme `Hugepagesize: 2048 kB` e
`HugePages_Free` de pelo menos 106 em `/proc/meminfo`, e execute `bench`; o
programa não configura `nr_hugepages`. As medições variam conforme a máquina
e a carga; o programa só anuncia ganho após comparar dados equivalentes.

Para ensaiar a apresentação em uma máquina já preparada, execute
`./scripts/presentation.sh`. O roteiro exige pelo menos 106 páginas HugeTLB
de 2 MiB livres e não reservadas por outros processos. Ele executa a suíte,
confirma histórico e dados nos dois modos, compara a saída dos roteiros e só
então imprime o benchmark com os dois tempos. Se o pool estiver indisponível,
ele sai com erro antes da medição. Para guardar a evidência, use
`./scripts/presentation.sh > /tmp/so-yuri-apresentacao.txt 2>&1` e examine o
arquivo produzido. Registre no documento de verificação os tempos e a página
observada **da máquina usada na apresentação**; a execução normal deste
repositório não substitui a validação HugeTLB.

O primeiro trabalho está preservado em
`context/trabalho-01-da-parte-pratica.zip`. Extraia-o em um diretório separado,
compile-o conforme o README contido no arquivo e apresente-o junto com este
simulador. Encerre sua execução antes do benchmark para não adicionar carga
concorrente. O roteiro acima verifica somente o segundo trabalho.

Roteiros de demonstração em `examples/`:

- `primeiro-exemplo.cmd`: mapa oficial de 64 B e uso de 25%.
- `nextfit.cmd`: volta circular em 32 B e uso de 81,25%.
- `defrag.cmd`: compara `init`, `end` e `opt` no estado oficial.
- `compare.cmd` e `compare-best.cmd`, `compare-worst.cmd`, `compare-next.cmd`:
  o mesmo preparo com uma alocação de 4 B nas quatro políticas.

Execute, por exemplo, `./build/memory_sim run examples/nextfit.cmd` ou
`./build/memory_sim visual examples/nextfit.cmd`. Os arquivos também podem
ser enviados à CLI por entrada padrão. `make test` confere os roteiros nas
três interfaces; sem pool HugeTLB, registra a equivalência física pendente.

```sh
make
make test
./build/memory_sim --help
./build/memory_sim cli
./build/memory_sim --pages normal cli
./build/memory_sim run caminho/do/roteiro.cmd
./build/memory_sim --pages huge run caminho/do/roteiro.cmd
./build/memory_sim visual caminho/do/roteiro.cmd
./build/memory_sim bench
make clean
```

No terminal visual, digite `n` para avançar, `b` para voltar, `r` para reiniciar,
`p 0,5` para reproduzir a cada meio segundo, `s` para pausar, `o caminho.cmd`
para abrir outro roteiro, `j`/`k` para percorrer a lista de blocos, `u`/`d`
para percorrer os eventos do passo e `q` para sair.
Confirme cada controle com Enter. `o` sem caminho cancela a seleção.

No mapa, `*` marca uma coluna que contém mais de um intervalo lógico, como
um bloco estreito entre buracos. A lista informa ID, endereço e tamanho de
cada bloco. O quadro indica a faixa visível de blocos e numera os eventos;
use os controles de navegação para ver os restantes. A verificação da
apresentação com HugeTLB está acompanhada em `docs/user-stories.md`.

`CC`, `CPPFLAGS`, `CFLAGS`, `LDFLAGS` e `LDLIBS` podem ser ajustados na chamada
do Make. O alvo `test` verifica a entrada mínima e exercita `init`, as quatro
políticas de alocação, liberação, consultas, roteiros e visualização, incluindo
falhas simuladas. O teste de controles em pseudoterminal usa Python 3 da
biblioteca padrão, apenas para automatizar a entrada e saída do terminal.
