# Decisões de implementação

## US-28 — Verificação da apresentação

O ensaio com pool real revelou uma expectativa errada no teste de sessão:
Next Fit começa no buraco após o ponteiro `@18`, antes de voltar ao buraco
liberado em `@0`. Corrigir a expectativa permitiu verificar a rota HugeTLB
sem modificar a regra do simulador. A execução de 03/12/2026 confirmou
páginas de 2 MiB, equivalência de dados e medição completa; tempos e ambiente
estão em `docs/verification.md`.

`scripts/presentation.sh` consulta o pool específico de 2 MiB em `sysfs` e
interrompe a demonstração quando ele não tem 106 páginas livres após
descontar páginas já reservadas. Com o
pool pronto, exige o teste de histórico e dados ativos em HugeTLB, a
equivalência de todos os roteiros e o sucesso do benchmark antes de aceitar
a comparação. O teste de Player exercita Next Fit, compactação `opt`, volta,
avanço e reinício nos modos normal e HugeTLB; quando o mapeamento real não
está disponível, informa a pendência. O script não reserva páginas, não
executa o primeiro trabalho e não transforma a medição normal em resultado
HugeTLB. O primeiro trabalho permanece no ZIP de contexto e deve ser
apresentado como projeto separado.

## US-27 — Sincronização do teste visual

O teste anterior procurava um trecho de texto no fluxo bruto do
pseudoterminal e descartava bytes do mesmo lote após encontrá-lo. Isso
permitia observar um quadro incompleto ou atribuir a um comando texto de
outro quadro. O leitor atual reconhece o início de cada redesenho e o
prompt final, preserva bytes restantes e só então verifica o conteúdo.
O quadro de terminal pequeno mostra as dimensões efetivas, para que o teste
confira 20×10 antes de pedir o retorno a 80×24. Os testes de exemplos
compartilham esse leitor; o simulador e os comandos acadêmicos não mudaram.

## US-26 — Mapa por intervalos e paginação visual

Cada coluna cobre um intervalo lógico, e não apenas o byte inicial. Quando
esse intervalo cruza fronteiras de blocos, a coluna recebe `*`; `#` e `.`
continuam reservados para intervalos inteiramente ocupados por um bloco ou
inteiramente livres. A lista com cores por ID mantém endereços e tamanhos
exatos, inclusive para blocos menores que uma coluna. A paginação separa
`j`/`k` para blocos e `u`/`d` para eventos. O resumo do comando permanece
visível enquanto os detalhes numerados mudam de página. O renderizador
reserva a parte inferior para aviso, controles e prompt e limita a largura
para evitar quebra automática na última coluna do terminal. No mínimo de
40×16, as estatísticas usam linhas compactas para liberar espaço aos eventos.

## US-25 — Entrega verificável

A conferência de entrega usa `git archive` para construir uma cópia limpa em
diretório temporário, executa `make test` com `-Werror`, consulta `--help`,
roda o roteiro de 64 B e confirma que `make clean` remove o binário. Esse
procedimento verifica as fontes e instruções versionadas sem depender de
artefatos locais. As histórias que exigem uma região HugeTLB real permanecem
pendentes quando o pool está vazio; a documentação não converte a execução
normal em evidência de comparação entre modos.

## US-24 — Roteiros de referência

Os três exemplos oficiais de 64 B, Next Fit e compactação foram copiados do
simulador teórico para `examples/`. `compare.cmd` conserva o roteiro original;
as variantes `compare-best.cmd`, `compare-worst.cmd` e `compare-next.cmd`
trocam somente a política da alocação de 4 B após o mesmo preparo. O teste
confere essa única diferença, as saídas de `run` e `cli`, e a reprodução de
todos os arquivos no terminal visual. O sinal de redimensionamento é zerado
antes de desenhar a tela, para não perder uma alteração recebida durante o
desenho.

## US-23 — Medição

`bench` cria sessões normais e HugeTLB de 212 MiB, aloca um único bloco em
cada uma e confere os mapeamentos antes do relógio. Cada repetição faz 5.000
passagens em passos de 4 KiB, com escrita `volatile` do byte `(passagem +
índice)`; o preparo e o resumo FNV-1a de todos os bytes ficam fora do tempo.
Três repetições alternam a ordem dos modos. O relatório imprime tempos,
mediana, tamanho mapeado, página observada, kernel, CPU e pool. Sem HugeTLB,
mede a base normal e informa que a comparação não foi validada; não calcula
ganho. A CLI retorna status diferente de zero nessa condição.

## US-22 — Inspeção das páginas

`page_region_inspect` procura em `/proc/self/smaps` o VMA que contém toda a
região mapeada. Exige `KernelPageSize` e `MMUPageSize` de 4 KiB com `nh` para
normal ou 2 MiB com `ht` para HugeTLB. O tamanho solicitado a `mmap` não é
usado como prova. A função devolve causa distinta para falha de leitura,
ausência do VMA, campos incompletos e incompatibilidade; o parser aceita um
fluxo fornecido pelo teste para verificar esses caminhos sem alterar o kernel.

## US-01 — Base de construção

O Makefile usa regras por padrão e dependências geradas pelo compilador. Aceita
configuração de compilador e flags por variáveis usuais do Make. O executável
inicial oferece somente `--help`; as operações serão adicionadas em histórias
posteriores, sem antecipar contratos de CLI ou mapeamento Linux.

## US-02 — Estado lógico

`model_state` possui os blocos ordenados, tamanho lógico, próximo ID e ponteiro.
Um bloco com ID zero é livre. `model_init` prepara a lista nova antes de
substituir a anterior; `model_copy` permite cópia independente para restauração.
`model_validate` confere cobertura, continuidade, IDs e ausência de buracos
adjacentes. A API recebe tamanho `int64_t`; a validação textual de números fora
dessa faixa é feita no parser da US-15.

## US-15 — Comandos e roteiros

O parser transforma os sete comandos em valores tipados, sem consultar ou
modificar a sessão. Aceita inteiros decimais com sinal e só rejeita como
sintaxe os valores malformados ou fora de `int64_t`; tamanho, ID e endereço
inválidos dentro da faixa seguem para as regras do núcleo. Linhas vazias ou
iniciadas por `#` são ignoradas. O carregador lê o arquivo por inteiro com
`getline`, conserva números de linha e só entrega a lista se todas as linhas
forem válidas. O chamador libera a origem textual de cada comando e a lista.

## US-03 — First Fit

`allocation_first_fit` percorre blocos por endereço, registra os buracos
examinados e prepara uma lista nova antes de publicar ID e ponteiro. O resultado
estruturado guarda o buraco escolhido e as métricas da falha. O módulo de
apresentação formata a mensagem prescrita sem colocar texto no núcleo. A lista
de buracos do resultado pertence ao chamador e deve ser liberada.

## US-04 — Liberação e coalescência

`release_by_id` e `release_by_address` usam a mesma transição interna. Ela
identifica o bloco ativo, agrega no máximo um buraco em cada lado, prepara nova
lista e só então publica o estado. O resultado registra o bloco liberado, os
vizinhos incorporados e o buraco final. ID seguinte e ponteiro permanecem
inalterados; erros de busca e de recurso também não mudam o estado.

## US-05 — Best Fit e Worst Fit

As três políticas implementadas compartilham a preparação e publicação da
alocação. Best Fit escolhe o menor buraco suficiente; Worst Fit escolhe o maior.
Ambos examinam todos os buracos por endereço. A comparação estrita mantém o
primeiro endereço em caso de empate. O cálculo de livre total e maior buraco
percorre toda a memória mesmo se First Fit já encontrou um encaixe.

## US-06 — Next Fit

Next Fit usa a mesma preparação e publicação das outras políticas. A seleção
começa no primeiro buraco cujo fim exclusivo excede o ponteiro, ou no primeiro
buraco quando nenhum satisfaz essa condição. Uma rotação da lista visita cada
bloco no máximo uma vez e registra os buracos em ordem de exame até encontrar
o primeiro suficiente. O buraco é usado desde seu início, mesmo se o ponteiro
estiver dentro dele. Apenas sucesso atualiza o ponteiro.

## US-07 — Consultas lógicas

`query_show` devolve uma visão de leitura dos blocos, IDs e ponteiro, válida
até a próxima transição. `query_stats` deriva ocupado, livre, quantidade de
buracos, maior buraco e percentual do estado validado. As consultas não criam
cópia nem alteram o estado; erro por memória não inicializada é estruturado.
Os valores usam apenas o tamanho lógico, sem arredondamento de páginas.

## US-08 — Região normal

`page_region` usa `mmap` privado e anônimo no Linux. O tamanho mapeado é
arredondado para a página base obtida por `sysconf`; o tamanho lógico limita os
acessos públicos. `MADV_NOHUGEPAGE` é solicitado antes da materialização com
zeros. A API retorna status e `errno` em vez de publicar um ponteiro inválido.
Se até a limpeza após uma falha de preparo falhar, o descritor mantém o
mapeamento para uma nova tentativa de liberação. A confirmação do tamanho de
página efetivo para o benchmark é feita pela US-22.

## US-09 — HugeTLB explícito

O modo `PAGE_MODE_HUGE` usa `MAP_HUGETLB` com o expoente 21 em
`MAP_HUGE_SHIFT`, exigindo páginas de 2 MiB. O tamanho mapeado é arredondado
para esse valor; endereços lógicos continuam em bytes. O retorno de `mmap`
é conferido antes de qualquer acesso. `ENOMEM`, falta de permissão e falta de
suporte recebem diagnóstico específico; não existe alternativa automática com
páginas normais. A observação do tipo de página efetivo é feita pela US-22.

## US-10 — Sessão e dados ativos

A sessão mantém um estado lógico e uma região mapeada no modo escolhido no
início. `init` prepara ambos como candidatos e só substitui os anteriores
depois de confirmar o novo mapeamento e liberar o antigo. A alocação opera
numa cópia do estado e escreve no buraco concedido antes de publicar ID e
ponteiro. O padrão de cada byte depende de ID e deslocamento, permitindo
conferir conteúdo após reutilização e futuras compactações. Liberação não
limpa bytes; a leitura pública exige ID ativo e impede acesso semântico a um
bloco liberado. Falhas de limpeza conservam a região pendente na sessão para
nova tentativa. A US-16 despacha comandos já analisados para esta sessão.

## US-16 — Despacho comum

`session_execute` recebe um comando tipado e chama as operações da sessão,
sem implementar novamente busca de buraco, liberação ou compactação. O
resultado devolve espécie do comando, linha, status do modelo e da página,
além do relatório próprio da operação. `show` e `stats` usam consultas da
sessão que verificam também a coerência entre estado lógico e região; antes de
`init`, retornam ausência de memória sem criar mapeamento. A visão de `show`
empresta os blocos até a próxima transição, e as listas de alocação e
compactação são liberadas pelo chamador. A formatação para a CLI cabe à
apresentação.

## US-11 — Compactação com buraco no fim

O núcleo calcula o layout para um corte entre blocos ocupados; `end` usa o
corte após o último. A lista candidata e o relatório de movimentos são
preparados antes de substituir o estado. Cada movimento conta o tamanho do
bloco cujo início mudou, sem considerar distância. O ponteiro volta a zero
mesmo quando nenhum bloco se move. A sessão usa esse resultado para mover os
bytes antes de publicar o novo estado.

## US-12 — Compactação com buraco no início

`init` usa o mesmo cálculo por corte, com `k=0`: todo o espaço livre fica antes
dos blocos ocupados, que mantêm a ordem. Somente inícios alterados entram no
relatório; estados vazios, cheios ou já nesse layout conservam zero movimentos.
O ponteiro volta a zero em todos os sucessos. A sessão move os bytes dos blocos
que mudam de início antes de confirmar o layout.

## US-13 — Corte de menor custo

`opt` avalia os cortes de zero ao número de blocos ativos. Para cada corte,
soma o tamanho dos blocos cujo início mudaria, independentemente da distância.
Os cortes são visitados em ordem crescente; em custo igual, o último mantém
o maior `k`. A lista de destino e o relatório são preparados apenas para o
corte vencedor, antes da publicação do estado.

## US-14 — Movimentação de dados

`session_compact` calcula a compactação em uma cópia do estado e valida todos os
intervalos de origem e destino antes de escrever. O prefixo que anda à esquerda
é movido em ordem crescente; o sufixo que anda à direita, em ordem decrescente.
`page_region_move` usa `memmove` para preservar bytes quando os intervalos do
mesmo bloco se sobrepõem. O estado candidato só substitui o anterior após os
movimentos; o custo acadêmico continua sendo a soma dos tamanhos lógicos dos
blocos que mudaram de endereço. A API de sessão devolve o relatório de
movimentos, que pertence ao chamador.

## US-17 — Mapa e CLI interativa

`text_print_map` expande os blocos lógicos somente na saída: imprime duas
linhas por trecho, com `#`/`.` e IDs completos. O trecho contém até 64 colunas;
quando algum ID usa mais de um dígito, menos endereços cabem em cada trecho.
Endereços e tamanhos aparecem completos na lista de blocos. `cli` lê até EOF,
mostra prompt apenas quando a entrada é um terminal e mantém a sessão após
erros de sintaxe ou de operação. O modo de página é escolhido antes do primeiro
`init`; sem `--pages`, usa região normal. A apresentação usa o resultado
estruturado da sessão e não recalcula alocações.

## US-18 — Execução de roteiros

`run ARQUIVO` abre o arquivo em modo binário e valida cada linha como UTF-8,
incluindo a rejeição de NUL, sequências incompletas, formas longas e pontos de
código inválidos. A lista de comandos só é entregue após leitura e validação
completas; arquivo ausente, falha de leitura ou erro sintático não iniciam a
sessão. A execução usa `session_execute` e a mesma apresentação da CLI, com
prefixo de linha nos erros de operação. Esses erros não interrompem os comandos
seguintes. `--pages` define o modo para todos os `init` do roteiro.

## US-19 — Histórico visual

O Player filtra `show` e `stats` ao carregar o roteiro e começa no passo zero,
sem memória. Cada passo guarda o resultado estruturado e cópias dos estados
antes e depois. Voltar e avançar após uma volta restauram essas cópias, sem
reexecutar o comando ou alterar o rastreio registrado. `session_restore`
prepara nova região, reconstrói somente bytes ativos pelo padrão de ID e
deslocamento e publica o estado depois de concluída a preparação. Um erro de
operação fica no histórico como passo sem transição. Troca de roteiro só
substitui comandos e histórico após validação integral.
O espaço para o estado posterior é reservado antes de executar o comando;
falha de alocação nessa preparação não avança o histórico nem a sessão.

## US-20 — Tela visual

O renderizador recebe explicitamente largura, altura e posição inicial da lista.
O mapa representa toda a memória em largura limitada, com cores por ID e
buracos distintos; a escala mostra os extremos e o ponteiro Next Fit. A lista
rolável mantém todos os IDs, endereços e tamanhos acessíveis quando um bloco é
estreito no mapa. Os resultados estruturados fornecem buraco escolhido,
rastreio de busca, coalescência, movimentos e mensagens de erro. Um terminal
menor que 40 por 16 recebe uma orientação em vez de desenho cortado.

## US-21 — Controles da visualização

O modo `visual` exige entrada e saída de terminal. Comandos de controle são
digitados e confirmados com Enter; `o [ARQUIVO]` permite abrir um roteiro sem
sair da interface e a forma sem caminho cancela a seleção. O intervalo é
analisado como decimal positivo com vírgula ou ponto, independentemente do
locale. Um único `poll` aguarda entrada ou o próximo prazo baseado em
`CLOCK_MONOTONIC`. Pausar, navegar manualmente, reiniciar, trocar roteiro ou
sair cancelam o prazo; o último passo encerra a reprodução. `SIGWINCH` provoca
nova consulta do tamanho do terminal e redesenho.
Na abertura de arquivo, o Player candidato é preparado e o arquivo é fechado
antes de substituir o Player atual; erro de leitura, sintaxe ou fechamento
conserva o roteiro e o passo anteriores.
