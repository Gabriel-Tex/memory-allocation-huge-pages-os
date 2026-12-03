# Verificação

## US-28 — Ensaio com HugeTLB real em 03/12/2026

Após a reserva externa, o pool de 2 MiB informou `Total: 106`, `Free: 106`
e `Rsvd: 0`. A primeira execução de `./scripts/presentation.sh` encontrou uma
expectativa incorreta em `tests/session_test.c`: após alocações em `@0` e
`@10`, o ponteiro Next Fit está em `@18`; ao liberar o primeiro bloco, a
alocação seguinte começa no buraco `@18`, como determina o núcleo, e não em
`@0`. A expectativa foi corrigida sem alterar o algoritmo.

Na segunda execução, `./scripts/presentation.sh` terminou com status zero.
`make test` confirmou a equivalência de histórico, compactação e dados ativos
nos dois modos; os sete roteiros tiveram saídas idênticas. Em Linux
7.0.0-42-generic, Intel Core i5-7200U, a carga de 212 MiB fez 5.000
passagens com passo de 4 KiB e 271.360.000 escritas por repetição. `smaps`
observou páginas normais de 4 KiB com `nh` e HugeTLB de 2 MiB com `ht`.
Os tempos normais foram 4,542872522 s, 4,654793976 s e 4,514130642 s
(mediana 4,542872522 s). Os tempos HugeTLB foram 3,028759521 s,
3,072936770 s e 3,062171299 s (mediana 3,062171299 s). Ambos os modos
produziram FNV-1a `172339bc00c22325`; nesta carga, HugeTLB foi 32,59%
mais rápido.

O primeiro trabalho foi extraído em `/tmp`, compilado com `make` e executado
separadamente com `./build/service 1 10000`: terminou com um cliente criado,
concluído e satisfeito, status zero. O ensaio técnico dos dois trabalhos foi
concluído; a apresentação à turma/professor ainda depende da equipe.

## US-28 — Preparação anterior sem pool

`make test` passou após a inclusão do teste condicional de histórico normal
e HugeTLB. Como `HugePages_Total: 0`, `HugePages_Free: 0`,
`HugePages_Rsvd: 0` e `Hugepagesize: 2048 kB`, o teste informou que a rota
HugeTLB continua pendente. O pool de 2 MiB em `sysfs` também informou zero
páginas livres e reservadas. `sh scripts/presentation.sh` saiu com status 1
antes da medição, indicando a necessidade de 106 páginas livres e não
reservadas; não alterou o pool. `./build/memory_sim bench` executou no Linux
7.0.0-42-generic, Intel Core i5-7200U, com 212 MiB e 271.360.000 escritas
por repetição. Os tempos normais foram 6,642376661 s, 6,643400036 s e
6,284916623 s (mediana 6,642376661 s); `smaps` confirmou 4 KiB e `nh`,
e o resumo de dados foi `172339bc00c22325`. O modo HugeTLB informou
indisponibilidade; não há tempo nem ganho medidos para ele.

O ZIP do primeiro trabalho foi extraído em `/tmp` e `make` gerou os binários
`service`, `analyst` e `client` em cópia temporária, sem modificar `context/`.
Sua execução conjunta com a demonstração e a verificação HugeTLB real
dependem do ambiente de apresentação. A US-28 e as histórias dependentes
de sucesso HugeTLB permanecem pendentes de aceite.

## US-27

O antigo `wait_text` em `tests/visual_control_test.py` retornava ao encontrar
texto em um lote lido do pseudoterminal e descartava os bytes seguintes.
Também não exigia o prompt que encerra o quadro. O teste passou a ler quadros
inteiros, conservando bytes posteriores e verificando `Atual: 20x10` no
quadro pequeno e o passo com mapa após o retorno a 80×24. O mesmo leitor foi
adotado nos testes de exemplos. Vinte execuções consecutivas de
`python3 tests/visual_control_test.py` passaram. Uma cópia limpa dos arquivos
rastreados, com as alterações desta história, executou cinco vezes seguidas
`make CFLAGS='-O2 -std=c17 -Wall -Wextra -Wpedantic -Werror' test`; todas
passaram. O teste não depende de configurar páginas HugeTLB.

## US-26

`build/visual_test` confirmou o roteiro `init 1000`, duas alocações de 1 B e
`freeid 1`: o bloco `id=2 @1 +1B` permaneceu na lista e a primeira coluna
do mapa virou `*`, sem mapa falsamente todo livre. Também confirmou volta e
reinício. Um roteiro com 20 alocações de 1 B, nove liberações e `defrag end`
gerou dez movimentos. O primeiro e o décimo ficaram acessíveis por índice;
os quadros renderizados tiveram até 20 linhas e largura inferior a 80 colunas
no terminal de 80×24, ou até 13 linhas e largura inferior a 40 colunas no de
40×16. O teste em pseudoterminal percorreu os eventos com `d`, voltou e
avançou novamente, recuperando o primeiro evento. `make test` passou após a
mudança. Uma execução isolada de `visual_control_test.py` ainda falhou no
redimensionamento e outra passou; a US-27 trata essa instabilidade.

## Revisão de aderência — 01/12/2026

O enunciado prático em `context/descfinal02.pdf` exige reescrita do simulador
teórico com Huge Pages, teste e impressão dos tempos normal e HugeTLB; a
apresentação deve ocorrer junto com o primeiro trabalho, mostrar o resultado
e ter o código disponível. O enunciado teórico dentro de
`context/simulador-de-alocacao-de-memoria.zip` define comandos, algoritmos,
desempates, exemplos de 64 e 32 B, compactação, roteiro e visualização. A
revisão confrontou essas fontes com código, testes, documentação e exemplos.

`make test` falhou na primeira execução em `tests/visual_control_test.py`, ao
esperar `Terminal pequeno` depois de `SIGWINCH`; a execução seguinte passou,
assim como `python3 tests/visual_control_test.py` isolado. Isso demonstra
instabilidade observada, sem identificar ainda se a causa está no teste, na
aplicação ou no agendamento do ambiente (US-27).

Um roteiro de quatro passos (`init 1000`, `alloc 1 first`, `alloc 1 first`,
`freeid 1`) no terminal de 100×30 terminou com `id=2 @1 +1B` ativo e 1 B
ocupado, mas a linha do mapa continha apenas pontos livres. Em outro roteiro,
20 alocações de 1 B, liberação dos IDs pares menores que 20 e `defrag end`
produziram dez movimentos; a partir do título do passo, o quadro emitido teve
30 linhas num terminal de 80×24, com os controles após a linha 28. Essas
reproduções motivam a US-26 e impedem considerar o aceite visual completo.

`./build/memory_sim bench` executou três repetições normais de
271.360.000 escritas em 212 MiB: 5,179644659 s, 4,539035998 s e
4,890052268 s (mediana 4,890052268 s); `/proc/self/smaps` confirmou
4 KiB e `nh`, e a integridade produziu FNV-1a `172339bc00c22325`.
`HugePages_Total` e `HugePages_Free` estavam em zero, com páginas de 2 MiB.
O programa informou HugeTLB indisponível, saiu com status 1 e não apresentou
tempo HugeTLB nem ganho. As verificações de sucesso listadas nas US-09, US-10,
US-14 e US-22 a US-25 seguem pendentes. A apresentação conjunta e a medição
real estão explicitadas na US-28.

## US-25

Em 01/12/2026, `git archive HEAD` gerou uma cópia limpa em `/tmp` do commit
`4d73e4b`. Nessa cópia, `make CFLAGS='-O2 -std=c17 -Wall -Wextra -Wpedantic
-Werror' test` passou no Linux 7.0.0-42-generic com GCC 13.3.0, incluindo
testes de falha, bordas, histórico, compactação, CLI, roteiros e terminal
visual em pseudoterminal. `--help` listou os quatro modos; `run` com o exemplo
de 64 B imprimiu 16 B ocupados e uso de 25,00%; `make clean` removeu o
binário. `git diff --exit-code -- context` confirmou que o material de contexto
não foi alterado, e `git check-ignore build/memory_sim` confirmou a exclusão
do artefato. `HugePages_Total` e `HugePages_Free` permaneceram em zero:
sucesso HugeTLB, equivalência lógica/física entre modos e comparação de
tempos continuam pendentes de reserva externa. O programa e a documentação
estão prontos para essa verificação, sem declarar as histórias dependentes
como concluídas.

## US-24

Em 01/12/2026, `python3 tests/examples_test.py` e `make test` passaram. Os
sete roteiros entregues foram executados por `run`, por `cli` e em
pseudoterminal no modo `visual`. O exemplo de 64 B terminou com IDs 1 e 3 em
`@0` e `@10`, 16 B ocupados e 25,00% de uso. Next Fit terminou com ID 4 em
`@24`, ID 5 em `@0`, 26 B ocupados, dois buracos, maior buraco 4 B e 81,25%
de uso. O roteiro de compactação mostrou custos `16/6/6` B e os destinos
oficiais. Com o mesmo preparo, a alocação do ID 9 de 4 B escolheu `@0`
(First), `@36` (Best), `@22` (Worst) e `@12` (Next). `HugePages_Total: 0`
impediu observar equivalência dos roteiros no modo HugeTLB; o teste registrou
essa pendência. A suíte também passou após a correção da perda eventual de
`SIGWINCH` durante o desenho do terminal.

## US-23

Em 01/12/2026, `make test` e a compilação completa com `-Werror` passaram.
No `benchmark_test`, quatro posições em passos de 4 KiB receberam cinco
passagens, totalizando 20 escritas; os
bytes fora do passo ficaram intactos. `./build/memory_sim bench` executou a
carga completa com C17, `-O2 -Wall -Wextra -Wpedantic` no Linux
7.0.0-42-generic, Intel Core i5-7200U. Em 212 MiB lógicos/mapeados,
271.360.000 escritas por repetição deram 4,282070741 s, 4,031929361 s e
4,126384889 s no modo normal; mediana 4,126384889 s, página observada de
4 KiB, resumo FNV-1a `172339bc00c22325` e integridade integral confirmada.
`HugePages_Total` e `HugePages_Free` eram zero; a execução saiu com status 1,
informou HugeTLB indisponível e não imprimiu tempo ou ganho para esse modo.
Sucesso HugeTLB, equivalência dos dados e comparação de tempos seguem
pendentes de pool externo de pelo menos 106 páginas livres de 2 MiB.

## US-22

Em 01/12/2026, `make build/page_inspection_test && ./build/page_inspection_test`
e `make test` passaram. O teste confirmou o mapeamento normal real de 5001 B com páginas de
4 KiB e `nh`, e conferiu registros sintéticos de HugeTLB 2 MiB com `ht`,
incompatibilidade, campos incompletos e VMA ausente. A tentativa real de
HugeTLB falhou com `ENOMEM` (errno 12); não foi declarado tamanho observado
para essa região. Nenhuma configuração do pool foi alterada.

## US-01

Em 30/11/2026, no Linux, `make`, `make test`, `./build/memory_sim --help`
e `make clean` terminaram com status zero. O executável foi produzido em
`build/memory_sim`; após a limpeza, ele não existia. A compilação usou C17 com
`-Wall -Wextra -Wpedantic`, sem avisos. `git check-ignore` confirmou que o
binário é ignorado; README, PDF de contexto e caminho de teste não são.

## US-02

`make test` executa `build/core_test`, que verifica estado não inicializado,
`init 64`, reinicialização, cópia independente e restauração, tamanhos zero e
negativo e rejeição de estados com lacuna ou ponteiro fora dos limites.
`build/model_failure_test` substitui `malloc` apenas no binário de teste e
confirma que falhas de preparação de `init` e de cópia não publicam estado.

## US-03

`make test` verifica a sequência oficial parcial de 64 bytes: IDs 1 e 2 em
`@0` e `@10`, buraco `@18 +46B` e ponteiro `@18`. Verifica encaixe exato,
memória cheia, busca que ignora buraco pequeno, ordem do rastreio, erro por
fragmentação com 12 bytes livres e maior buraco de 4, mensagem literal e
preservação de ID e ponteiro. O teste de falhas força erro ao preparar tanto
o rastreio quanto a lista candidata, sem publicar transição.

A compilação com `-Werror` e os testes com AddressSanitizer e
UndefinedBehaviorSanitizer passaram. LeakSanitizer não funciona neste ambiente
sob `ptrace`; a execução usou `ASAN_OPTIONS=detect_leaks=0`.

## US-04

`make test` verifica liberação equivalente por ID e endereço, rejeição de ID
inexistente, endereço interno, início livre e endereço fora da memória.
Exercita coalescência à esquerda, à direita e dos dois lados, confere buracos
registrados no resultado, ausência de buracos adjacentes, ID não reutilizado e
ponteiro preservado. O teste de falha de `malloc` confirma que a liberação não
publica um estado parcial.

## US-05

`make test` verifica Best Fit no menor buraco suficiente e Worst Fit no maior,
com buracos de 8, 12, 8 e 20 bytes. Confere que o resultado registra todos os
buracos em ordem de endereço e que um empate entre dois buracos de 8 bytes
escolhe o de menor endereço em ambas as políticas. Com 16 bytes livres em
dois buracos de 8, um pedido de 9 falha com a mensagem prescrita e preserva
ID e ponteiro. A suíte completa também passou com `-Werror`, AddressSanitizer e
UndefinedBehaviorSanitizer (`ASAN_OPTIONS=detect_leaks=0`, pela limitação do
LeakSanitizer sob `ptrace` neste ambiente).

## US-06

`make test` executa `build/next_fit_test`. O exemplo oficial de 32 bytes
produziu ID 4 em `@24 +4B` e ID 5 em `@0 +6B`, com ponteiro `@6`. O rastreio
da volta registra `@28` antes de `@0`. Os testes também conferem ponteiro dentro
de um buraco, ponteiro no fim da memória, liberação sem movimento do ponteiro,
erro de tamanho e falha por fragmentação sem alteração de estado. O teste de
falhas de `malloc` cobre preparação do rastreio e do estado candidato.

## US-07

`make test` executa `build/query_test`. Sem `init`, as consultas retornam
ausência de memória. Com 64 bytes vazios, informam 0 ocupados, 64 livres e um
buraco; com 64 bytes ocupados, informam 100% de uso e nenhum buraco. No estado
final do exemplo oficial Next Fit, confirmam 26 B ocupados, 6 B livres, dois
buracos, maior buraco 4 B e uso 81,25%. Uma cópia do estado confirma que mapa
e estatísticas não alteram blocos, ID seguinte ou ponteiro. O teste de 5001 B
confirma que as métricas usam tamanho lógico. A suíte completa passou com
`-Werror`, AddressSanitizer e UndefinedBehaviorSanitizer; LeakSanitizer foi
desabilitado neste ambiente sob `ptrace`.

## US-08

`make test` verifica mapeamento normal de 5001 B, arredondamento para a página
base, materialização com zeros, escrita e leitura no último byte lógico,
rejeição de acesso além dele, tamanho zero, overflow e liberação. Um binário de
teste injeta falhas de `mmap`, `madvise` e `munmap`, inclusive durante a limpeza,
e confirma diagnóstico sem acesso a `MAP_FAILED`. A suíte passou com `-Werror`,
AddressSanitizer e UndefinedBehaviorSanitizer (`detect_leaks=0` pela limitação
do ambiente sob `ptrace`). Não foi impresso rótulo de tamanho de página medido.
A opção `--pages normal` e o padrão normal foram verificados no executável
pela US-17; o exemplo oficial de 64 B produziu o mesmo mapa e as mesmas métricas.

## US-09

Neste ambiente, `/proc/meminfo` informou `HugePages_Total: 0`,
`HugePages_Free: 0` e `Hugepagesize: 2048 kB`. A tentativa real de mapear 1 B
lógico no modo HugeTLB retornou `ENOMEM` e o diagnóstico de páginas reservadas
insuficientes; a região permaneceu vazia. O teste com falha injetada confirmou
`MAP_HUGETLB`, expoente 21, arredondamento para 2 MiB e ausência de fallback.
A suíte passou com `-Werror`, AddressSanitizer e UndefinedBehaviorSanitizer.
Sucesso com pool, equivalência entre modos e confirmação por `smaps` ainda não
foram observados neste ambiente; a história permanece pendente de verificação
com páginas HugeTLB disponíveis.

## US-10

`make test` verifica na sessão normal bytes determinísticos de blocos ativos,
ausência de escrita além do bloco concedido, leitura rejeitada depois de
`free`, sobrescrita completa da área reutilizada e reinicialização de estado
e região. Falhas injetadas de `mmap`, `madvise`, `munmap`, alocação dinâmica e
escrita física preservam estado e dados ativos; escrita parcial em área ainda
livre é sobrescrita integralmente na tentativa seguinte. A sessão conserva
mapeamentos cuja limpeza falha e tenta liberá-los na próxima operação ou saída.
O teste condicional de equivalência entre modos executou apenas a variante
normal: `HugePages_Total: 0` impediu criar a região HugeTLB. A história
permanece pendente dessa verificação. A suíte passou com `-Werror`,
AddressSanitizer e UndefinedBehaviorSanitizer (`detect_leaks=0` sob `ptrace`).

## US-11

`make test` executa `build/compaction_test`. No exemplo oficial de 64 B,
`defrag end` move apenas ID 3 de `@18` para `@10`, com 1 bloco e 6 B
deslocados; o buraco final é `@16 +48B`, ID seguinte permanece 4 e ponteiro
volta a zero. `freeaddr 18` é rejeitado e `freeaddr 10` libera o bloco movido.
Memória vazia, cheia e já compacta não geram movimento ou buraco de tamanho
zero. Falhas injetadas de alocação ao preparar lista ou relatório preservam
estado. A suíte passou com `-Werror`, AddressSanitizer e
UndefinedBehaviorSanitizer (`detect_leaks=0`). A sessão também preserva os bytes
dos IDs 1 e 3 após `end`, inclusive quando o movimento se sobrepõe à origem.

## US-12

`make test` verifica o exemplo oficial de 64 B: `defrag init` deixa o buraco
`@0 +48B`, move ID 1 de `@0` para `@48` e ID 3 de `@18` para `@58`, relatando
2 blocos e 16 B deslocados. Ordem, tamanhos, IDs e ponteiro são conferidos.
Nova compactação no mesmo layout informa zero movimentos; memória vazia e
cheia também permanecem válidas sem buraco de tamanho zero. Falhas injetadas
nas duas alocações preparatórias preservam o estado. A suíte passou com
`-Werror`, AddressSanitizer e UndefinedBehaviorSanitizer (`detect_leaks=0`).
Na sessão, `init` preserva os bytes dos IDs 1 e 3 nos destinos `@48` e `@58`.

## US-13

`make test` verifica que o exemplo oficial de 64 B escolhe `k=2`, move ID 3
de `@18` para `@10` e relata 1 bloco e 6 B, vencendo o empate com `k=1`.
Com um único buraco intermediário, `opt` escolhe `k=1` com custo zero e sem
movimento. Memória vazia escolhe `k=0`; memória cheia desempata pelo maior
`k`, sem criar buraco. Ponteiro, IDs, destinos e invariantes são conferidos.
Falhas injetadas nas alocações preparatórias não publicam transição.
Na sessão, `opt` preserva os bytes ativos após o movimento e mantém o custo
lógico de 6 B. A suíte completa passou também com `-Werror`, AddressSanitizer
e UndefinedBehaviorSanitizer (`ASAN_OPTIONS=detect_leaks=0`).

## US-14

`make test` executa `build/session_test`, `build/session_fault_test` e
`build/page_region_test`. As três opções foram aplicadas ao exemplo oficial de
64 B, com custos de 6, 16 e 6 B; todos os bytes dos IDs ativos foram conferidos
por ID e deslocamento após cada movimento. Casos de 32 B cobrem sobreposição
à esquerda e à direita; um cenário de 64 B move vários blocos com buracos
intermediários. `freeaddr` no novo início encontra o bloco movido. Opção
inválida, falha de alocação ao preparar estado e falha injetada no primeiro
movimento conservam estado e dados anteriores. `page_region_move` rejeita
intervalo além do tamanho lógico. A suíte passou com C17, `-Wall -Wextra
-Wpedantic -Werror`, AddressSanitizer e UndefinedBehaviorSanitizer
(`ASAN_OPTIONS=detect_leaks=0`). O teste de compactação em HugeTLB está
preparado, mas não executou a rota de sucesso porque `HugePages_Total: 0`.

## US-15

`make build/command_test && ./build/command_test` passou com C17 e
`-Wall -Wextra -Wpedantic`. O teste cobre os sete comandos, as quatro políticas
e as três opções de compactação; sinais e extremos de `int64_t`; quantidade de
argumentos; número decimal malformado ou fora da faixa; nomes desconhecidos;
linhas em branco e comentários. Um roteiro válido conserva as linhas dos
comandos após filtrar comentários; um erro sintático na linha 4 descarta todo
o roteiro, inclusive comandos anteriores. Um byte NUL no arquivo é rejeitado
na linha correspondente.

## US-16

`make build/execution_test && ./build/execution_test` passou. O teste despacha
os sete tipos de comando e todas as políticas de alocação e compactação,
confere status e linha de erros sem `init`, ID inexistente, tamanho inválido e
falta de espaço, e executa comandos posteriores ao erro. No exemplo de 64 B,
`defrag opt` deixa IDs 1 e 3 em `@0` e `@10`, com 16 B ocupados, 48 B livres,
um buraco e 25% de uso; o byte do ID 3 permanece íntegro. Em uma sequência
Next Fit de 32 B, cada estado após despacho foi comparado a chamadas diretas
da sessão, incluindo erro de alocação, liberação e compactação. `show` e
`stats` não mudam ID ou ponteiro; antes de `init`, não criam mapeamento.
A suíte completa passou com `-Werror`, AddressSanitizer e
UndefinedBehaviorSanitizer (`ASAN_OPTIONS=detect_leaks=0`).

## US-17

`sh tests/cli_test.sh` passou. A CLI reproduziu o exemplo oficial de 64 B:
mapa com 16 posições ocupadas, IDs 1 e 3 em `@0` e `@10`, 16 B ocupados, 48 B
livres, um buraco e 25,00% de uso (impresso como `25.00%`). `show` e `stats`
foram consultados em sequência. Outro fluxo verificou erro antes de `init`,
falta de espaço, `defrag end`, comando sintaticamente inválido e continuação até
o próximo `stats`. Com ID 10, o identificador apareceu completo e as linhas do
mapa ficaram limitadas a 66 caracteres, incluindo colchetes. `--pages normal`
e o modo normal padrão executaram a sessão.

## US-18

`sh tests/run_test.sh` passou. O roteiro oficial Next Fit de 32 B produziu a
mesma saída em `run` e em `cli`, inclusive `show` e `stats`; o ID 5 ficou em
`@0 +6B`, com 26 B ocupados, 6 B livres e uso 81,25%. Erros de operação nas
linhas 1, 4 e 5 foram identificados, e o mapa final mostrou que a execução
continuou. Erro sintático na linha 4, arquivo ausente, diretório usado como
roteiro, byte NUL e UTF-8 inválido foram rejeitados sem saída de nenhum comando
anterior. `--pages normal` usou o
modo escolhido. Com `HugePages_Total: 0`, `--pages huge run` informou a falta
de HugeTLB e não criou memória normal implicitamente; o modo desconhecido foi
rejeitado. A rota de sucesso HugeTLB permanece pendente de pool reservado.
`make test` passou na compilação padrão e com `-Werror`, AddressSanitizer e
UndefinedBehaviorSanitizer (`ASAN_OPTIONS=detect_leaks=0`).

## US-19

`make build/player_test && ./build/player_test` passou. O roteiro Next Fit de
32 B contém sete passos visuais após filtrar `show` e `stats`; o passo zero não
tem memória. Avanço até o fim e volta até o início respeitam limites. Voltar do
ID 5 e avançar novamente recuperou o mesmo resultado, ID seguinte, ponteiro e
byte ativo. Outro roteiro cobriu falha de alocação como passo, coalescência,
`defrag end`, novo `init`, volta e integridade do ID 3 após movimentação. Erro
sintático na troca de roteiro preservou o passo atual; roteiro vazio ficou em
zero passos.
`build/player_fault_test` injetou falha de reserva para o registro posterior e
para a lista de histórico; nenhuma avançou o passo nem alterou a sessão.

## US-20

`make build/visual_test && ./build/visual_test` passou. O renderizador mostrou
passo zero sem memória, mapa colorido da memória de 32 B com escala `@0..@31`,
ponteiro Next Fit, buraco escolhido e ordem dos examinados na alocação,
buraco final após liberação, movimento de `defrag` e falha de alocação. Métricas
e lista de blocos apareceram no mesmo quadro; deslocar a lista permitiu ver
bloco e buraco fora do início. Com 20 colunas por 10 linhas, exibiu mensagem
de terminal pequeno.

## US-21

`python3 tests/visual_control_test.py` executou o binário em pseudoterminal e
passou. Verificou recusa sem terminal, carregamento inicial, intervalo inválido,
reprodução com `0,05`, parada no fim, volta, pausa, avanço manual que cancela a
reprodução, reinício, cancelamento da escolha de arquivo, arquivo ausente e
erro sintático preservando o passo, escolha de novo roteiro e saída. O
redimensionamento para 20×10 exibiu a orientação de terminal pequeno; ao
retornar a 80×24, o passo continuou visível. `visual_parse_interval` também
aceitou `0,5` e `0.5` e rejeitou zero, negativo e escrita inválida.
`make test` passou com a compilação padrão; a suíte com `-Werror`,
AddressSanitizer e UndefinedBehaviorSanitizer também foi executada
(`ASAN_OPTIONS=detect_leaks=0`).
