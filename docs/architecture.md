# Arquitetura planejada — simulador de alocação de memória em C

**Estado:** implementação incremental. A base C17, o núcleo lógico com `defrag end/init/opt`, os mapeamentos normal e HugeTLB, a sessão com movimentação dos dados ativos, o parser, a CLI, os roteiros, a visualização em terminal, a inspeção das páginas e a medição estão implementados; sucesso do HugeTLB ainda depende de pool externo. A estrutura abaixo descreve arquivos previstos e implementados; o andamento está em [user-stories.md](user-stories.md).

## 1. Fontes, objetivo e limites

O trabalho prático em `context/descfinal02.pdf` pede reescrever o simulador de alocação de memória do trabalho teórico com Huge Pages, elaborar um teste e imprimir o tempo de execução normal e o tempo com Huge Pages. O simulador Python em `context/simulador-de-alocacao-de-memoria.zip` define o comportamento que será preservado: comandos, algoritmos, mapa, estatísticas, roteiros e reprodução visual passo a passo. `context/trabalho-01-da-parte-pratica.zip` serve de referência para a organização em C, uso de Make, separação entre domínio e recursos Linux, e verificação. As exigências de processos, escalonador e atendimento do primeiro trabalho **não** se aplicam a este simulador.

Entre as anotações de Yuri, `context/classroom-notes/hugetest.c` demonstra um teste de acessos espaçados por 4 KiB em regiões normal e HugeTLB; ele orienta a carga de comparação, mas seus valores e sua implementação não são exigências adicionais do enunciado. `escrita-terminal.c` mostra escrita direta no terminal, recurso possível para a apresentação. `leitura-disco.c` exercita acesso a dispositivo de bloco e não pertence ao gerenciamento de memória pedido neste trabalho.

A reescrita terá uma única implementação das regras de alocação, utilizada pela CLI, pelos roteiros, pela interface visual e pelo teste de desempenho. A visualização será feita em terminal interativo, forma aceita pelo enunciado teórico. O código será C17 para Linux. Não haverá dependência de biblioteca gráfica nem introdução de threads ou processos sem necessidade.

O modelo didático continua sendo uma memória **lógica contígua de tamanho variável**, com endereços e tamanhos inteiros em bytes. HugeTLB modifica o mapeamento da região de dados do processo no Linux; não transforma cada bloco lógico em uma página, não altera as estratégias de encaixe e não introduz paginação, endereços virtuais de processos simulados ou fragmentação interna nas estatísticas acadêmicas. A diferença entre tamanho lógico e tamanho físico mapeado será relatada no teste, sem misturar os dois valores em `show` ou `stats`.

## 2. Dependências e fluxo

```text
CLI / roteiro ──→ parser ─────┐
terminal visual → Player ─────┼→ Session → núcleo de simulação
teste → carga determinística ─┘       │                 │
                                     │                 └→ estado lógico de blocos
                                     └→ região física Linux (normal ou HugeTLB)
```

- `core` representa o estado e calcula transições, estatísticas e informações de cada passo. Não lê arquivos, imprime, mede tempo nem chama o Linux.
- `platform` encapsula mapeamento, acesso à região física e relógio monotônico. Não escolhe buracos nem interpreta comandos.
- `app` interpreta e despacha comandos, coordena a transição lógica com a alteração da região física, controla o histórico visual e executa a carga de medição.
- `presentation` recebe estados e resultados estruturados para desenhar CLI e terminal visual. Não modifica blocos diretamente.

O parser é compartilhado pela CLI, pelos roteiros e pela visualização. O teste gera sua carga sem texto intermediário; ele usa a mesma sessão e a mesma região de dados dos demais modos. A sessão coordena o núcleo lógico com a região física. Essa região não é uma segunda representação dos blocos: metadados de ocupação, IDs e buracos existem somente no estado lógico. Seus bytes permitem demonstrar o efeito real do tipo de página e verificar que a compactação preserva conteúdo.

## 3. Modelo e contratos funcionais

Cada bloco guarda `start`, `size` e `id`; `id = 0` representa espaço livre. O intervalo é `[start, start + size)`, com fim exclusivo. O estado guarda `total_size`, blocos ordenados, `next_id` e `next_fit_cursor`; antes de `init`, não há estado inicializado. Seus invariantes são: tamanho positivo, cobertura integral de `[0, total_size)`, ausência de sobreposição e lacunas, buracos não adjacentes, IDs ativos únicos e ponteiro no intervalo de `0` até `total_size`. O bloco lógico não guarda ponteiro para o mapeamento Linux.

O núcleo prepara uma transição candidata e um resultado estruturado antes de publicá-la. A sessão confirma a alteração física correspondente e só então torna o novo estado visível. Falhas de argumento, falta de espaço ou de recurso preservam o estado anterior. Em `init`, a nova região é obtida e verificada antes de liberar a anterior. No início de uma sessão, o modo de página é fixado como `normal` ou `huge`; um novo `init` usa o mesmo modo.

| Operação | Contrato preservado do simulador anterior |
| --- | --- |
| `init tamanho` | Exige tamanho positivo; cria um buraco único, redefine próximo ID para 1 e ponteiro para 0. Nova chamada reinicia a simulação. |
| `alloc tamanho algoritmo` | Aceita `first`, `best`, `worst` ou `next` e exige tamanho positivo; coloca o bloco no início do buraco escolhido, mantém a sobra livre e emite ID sequencial. Sucesso atualiza o ponteiro para o fim do novo bloco, qualquer que seja o algoritmo. Falha não consome ID nem move ponteiro. |
| `freeid id` / `freeaddr endereço` | Liberam somente um bloco ativo; `freeaddr` exige o endereço inicial. Unem buracos livres adjacentes, sem mover o ponteiro. |
| `show` / `stats` | Consultam sem alterar estado. `stats` informa total, ocupado, livre, quantidade de buracos, maior buraco e uso efetivo. Buracos são a medida de fragmentação externa exigida. |
| `defrag opção` | Aceita `init`, `end` ou `opt`; preserva ordem, IDs e conteúdo de blocos ativos, deixa no máximo um buraco e zera o ponteiro. Relata blocos movidos e soma dos seus tamanhos. |

First Fit escolhe o primeiro buraco suficiente; Best Fit, o menor; Worst Fit, o maior. Empates de Best e Worst usam o menor endereço. Next Fit começa no primeiro buraco cujo fim exclusivo é maior que o ponteiro, examina o buraco inteiro mesmo quando o ponteiro cai dentro dele, percorre circularmente cada buraco no máximo uma vez e aloca no início do primeiro suficiente. Falha por falta de espaço mantém a mensagem prescrita: `Erro: sem espaço contíguo para <N> bytes (livre total: X, maior buraco: Y)`.

Na compactação, `init` coloca os blocos ocupados no fim; `end`, no início. `opt` avalia os cortes entre os blocos ocupados: os `k` primeiros ficam no início e os restantes no fim. O custo soma o tamanho de cada bloco cujo início muda, independentemente da distância; empate escolhe o maior `k`. A movimentação física usa ordem segura para intervalos sobrepostos: prefixo da esquerda para a direita e sufixo da direita para a esquerda. Não há bloco livre de tamanho zero quando a memória está cheia.

O resultado de uma operação transporta sucesso ou erro, bloco afetado, buraco escolhido, ordem dos buracos examinados, vizinhos unidos, buraco final, movimentos e custo. O texto de apresentação é gerado fora do núcleo. Consultas e erros não produzem transição. O estado e o resultado podem ser inspecionados pelos testes sem depender de sequências ANSI ou de saída no terminal.

## 4. Páginas Linux e consistência dos dados

`page_region` reserva um intervalo anônimo privado com `mmap`. O tamanho físico é arredondado com verificação de overflow para um múltiplo do tamanho de página do modo; o tamanho lógico continua sendo o fornecido em `init`. A região normal recebe `MADV_NOHUGEPAGE` para impedir sua promoção por Transparent Huge Pages. A região HugeTLB usa `MAP_HUGETLB` e a seleção explícita de 2 MiB. Os dois modos usam `mmap` para que o tipo de página seja a variável principal; o `malloc` normal de `hugetest.c` é um exemplo de aula, não um contrato. Se o kernel não oferecer essa página, se a reserva não estiver disponível ou se o processo não puder obtê-la, o modo `huge` falha com diagnóstico; ele nunca executa sobre páginas normais enquanto se declara HugeTLB. Falha de mapeamento ou de preparo da região deve ser verificada antes de qualquer acesso. Essas propriedades seguem a [documentação de HugeTLB do kernel](https://cdn.kernel.org/doc/html/latest/admin-guide/mm/hugetlbpage.html) e as páginas de manual de [mmap](https://man7.org/linux/man-pages/man2/mmap.2.html) e [madvise](https://man7.org/linux/man-pages/man2/madvise.2.html).

Depois do mapeamento, a sessão escreve na região para materializar as páginas antes da comparação. Cada `alloc` inicializa os bytes do novo bloco com um padrão determinístico baseado no ID e no deslocamento dentro dele. `freeid` e `freeaddr` tornam os bytes semanticamente inacessíveis, sem adicionar custo obrigatório de limpeza; uma alocação posterior sobrescreve toda a nova área. `defrag` move os bytes dos blocos ativos para os destinos calculados. O padrão torna possível verificar restauração e integridade sem mudar a saída acadêmica, que descreve apenas blocos.

O Player guarda estados lógicos e resultados completos por passo. Ao voltar, reconstrói o conteúdo dos blocos ativos a partir do padrão determinístico e restaura o estado anterior inteiro, inclusive IDs e ponteiro; avançar novamente pode reutilizar o resultado registrado. Essa reconstrução pertence à navegação didática e fica fora da medição de desempenho. Trocar roteiro só substitui o atual após leitura e validação completas.

A conferência do mapeamento identifica a região em `/proc/self/smaps` e verifica o tamanho de página e os indicadores `ht` (HugeTLB) ou `nh` (sem THP), quando disponíveis. O rótulo "4 KiB" só pode ser impresso se esse for o tamanho observado no modo normal; o rótulo "2 MiB" exige confirmação no modo HugeTLB. A simples presença de páginas HugeTLB no sistema ou um `mmap` bem-sucedido não substitui a conferência do mapeamento usado pelo teste. Se a evidência do tamanho de página não estiver disponível, o teste informa que a comparação não foi validada, sem afirmar ganho. A interpretação desses campos segue a página de manual de [smaps](https://man7.org/linux/man-pages/man5/proc_pid_smaps.5.html).

## 5. Comandos e apresentação

A interface implementada é `memory_sim [--pages normal|huge] cli`, `memory_sim [--pages normal|huge] run ARQUIVO`, `memory_sim [--pages normal|huge] visual [ARQUIVO]` e `memory_sim bench`; o padrão é `normal` para as interfaces da sessão. O parser aceita um comando por linha, linhas vazias e comentários iniciados por `#`; identifica número da linha e valida a sintaxe do roteiro inteiro antes da execução. Erros de execução são apresentados no passo correspondente e permitem continuar. `show` e `stats` são executados na CLI e ignorados na contagem de passos visuais, porque o mapa e as métricas permanecem visíveis.

O terminal visual recebe um roteiro na inicialização ou por escolha de caminho na própria interface. Mostra passo atual e total, comando, mensagem, estatísticas, mapa proporcional da memória inteira, escala de endereços, ponteiro Next Fit e buracos examinados e escolhido. Destaca o bloco alocado ou liberado, os buracos unidos e cada bloco movido pelo `defrag`. Cada bloco ativo recebe cor derivada do ID e rótulo legível; buracos têm representação distinta. Uma lista rolável mantém ID, início e tamanho acessíveis quando o mapa for estreito. O terminal usa sequências ANSI e recursos POSIX de entrada/temporização, sem biblioteca gráfica. Se não houver terminal interativo, `visual` informa a limitação e a CLI continua disponível.

Controles por linha terminada em Enter: `n` avança, `b` volta, `r` reinicia, `p INTERVALO` reproduz, `s` pausa, `o [ARQUIVO]` escolhe roteiro, `j`/`k` percorrem a lista e `q` sai. O intervalo automático aceita decimal com vírgula ou ponto, deve ser positivo e usa somente um temporizador. A reprodução para no fim; avanço ou volta manual, reinício, troca de roteiro e saída cancelam o agendamento. O passo zero, antes do primeiro `init`, não contém memória. Um erro de operação conta como passo e conserva o estado.

## 6. Estrutura prevista e função de cada arquivo

Os caminhos abaixo formam a estrutura alvo. Já existem `Makefile`, `.gitignore`, `README.md`, os documentos, `src/main.c`, os módulos atuais de `src/core/`, `src/platform/page_region.[ch]`, `src/app/session.[ch]`, `src/presentation/text.[ch]` e os testes correspondentes; os demais permanecem previstos. Os testes de falha injetam erros somente nos binários de teste. Cada `.h` declara tipos e operações expostos pelo módulo; cada `.c` implementa o respectivo contrato. Símbolos externos são prefixados pelo módulo; funções, variáveis e campos usam `snake_case`, e constantes usam `UPPER_SNAKE_CASE`.

| Caminho | Função |
| --- | --- |
| `Makefile` | Compilar em C17 com avisos habilitados; oferecer construção, testes, execução do teste de desempenho e limpeza. |
| `.gitignore` | Ignorar `build/`, caches, logs e arquivos temporários sem excluir fontes, roteiros, documentação ou PDFs de contexto. |
| `README.md` | Explicar requisitos de ambiente, compilação, comandos, visualização, configuração externa de HugeTLB e leitura dos resultados. |
| `docs/architecture.md` | Manter contratos, estrutura, limites do modelo e estado real da arquitetura. |
| `docs/implementation-decisions.md` | Registrar decisões implementadas, alternativas descartadas e resultados observados. |
| `docs/user-stories.md` | Organizar pré-requisitos, critérios de aceite, andamento e evidências das funcionalidades. |
| `docs/verification.md` | Registrar testes executados, ambientes e medições comparáveis, incluindo falhas de disponibilidade. |
| `src/main.c` | Interpretar modo e opções de linha de comando; iniciar CLI, roteiro, visualização ou benchmark. |
| `src/core/model.h` | Declarar bloco, estado lógico e operações de consulta/cópia para os outros módulos do núcleo. |
| `src/core/model.c` | Criar, copiar e validar estados e invariantes dos blocos. |
| `src/core/allocation.h` | Declarar a seleção de buracos e o rastreio de busca. |
| `src/core/allocation.c` | First, Best, Worst e Next Fit implementados sem I/O. |
| `src/core/release.[ch]` | Implementar liberação por ID ou início do bloco e coalescência; implementado. |
| `src/core/query.[ch]` | Expor visão de leitura e estatísticas lógicas; implementado. |
| `src/core/compaction.h` | Declarar resultado, movimentos e as três opções de compactação; implementado. |
| `src/core/compaction.c` | Avaliar cortes e publicar `end`, `init` e `opt`; implementado. |
| `src/core/simulator.h` | Expor o tipo opaco do simulador, opções, resultados, estatísticas e funções `simulator_...`. |
| `src/core/simulator.c` | Preparar e confirmar transições lógicas; executar consultas sem saída textual. |
| `src/platform/page_region.h` | Declarar criação, leitura, escrita, movimentação e liberação dos modos normal e HugeTLB. |
| `src/platform/page_region.c` | Encapsular `mmap`, `madvise`, `munmap`, preparo e `memmove` nos dois modos. |
| `src/platform/page_inspection.[ch]` | Inspecionar o VMA efetivo em `smaps` e diagnosticar evidência ausente ou incompatível; implementado. |
| `src/platform/clock.h` | Declarar leitura de tempo monotônico e diferença de duração; implementado. |
| `src/platform/clock.c` | Encapsular `clock_gettime` e tratamento de erro; implementado. |
| `src/app/command.h` | Declarar comando analisado, origem e erro de sintaxe; implementado. |
| `src/app/command.c` | Analisar linha e validar roteiro inteiro antes da execução; implementado. |
| `src/app/session.h` | Expor `init`, alocação, liberação, compactação e consultas com modo fixo; implementado. |
| `src/app/session.c` | Coordenar candidato lógico, dados físicos e publicação, inclusive movimentos da compactação; implementado. |
| `src/app/execution.[ch]` | Despachar comandos tipados à sessão e devolver resultados estruturados com linha e status; implementado. |
| `src/app/player.h` | Expor carregamento, avanço, volta, reinício e estado do reprodutor; implementado. |
| `src/app/player.c` | Manter passos e resultados e restaurar estado e conteúdo; implementado. |
| `src/app/benchmark.h` | Declarar carga fixa e relatório da comparação; implementado. |
| `src/app/benchmark.c` | Gerar carga determinística, executar ambos os modos e calcular tempos e integridade; implementado. |
| `src/presentation/benchmark.[ch]` | Imprimir tempos, condições de máquina, integridade e diagnóstico; implementado. |
| `src/presentation/text.h` | Declarar formatação textual de mapa, estatísticas e resultados; implementado. |
| `src/presentation/text.c` | Produzir texto da CLI sem modificar o simulador; implementado. |
| `src/presentation/cli.h` | Declarar sessão interativa e execução de roteiro; implementado. |
| `src/presentation/cli.c` | Ler comandos, validar roteiro completo, apresentar resultados e erros com linha; implementado. |
| `src/presentation/visual.h` | Declarar renderizador e execução interativa; implementado. |
| `src/presentation/visual.c` | Desenhar mapa, escala, detalhes e destaques; controlar reprodução e entrada do usuário; implementado. |
| `examples/primeiro-exemplo.cmd` | Reproduzir o exemplo oficial de 64 bytes; implementado. |
| `examples/nextfit.cmd` | Reproduzir o exemplo oficial de 32 bytes e a volta circular; implementado. |
| `examples/defrag.cmd` | Comparar custos e posições das três compactações; implementado. |
| `examples/compare*.cmd` | Comparar as quatro políticas mudando uma alocação após o mesmo preparo; implementado. |
| `tests/core_test.c` | Verificar invariantes, algoritmos, métricas e compactação. |
| `tests/session_test.c` | Verificar parser, comandos, erros e consistência entre lógica e bytes. |
| `tests/player_test.c` | Verificar roteiro, limites, volta, reinício e restauração exata. |
| `tests/page_region_test.c` | Verificar modos de mapeamento e diagnóstico de HugeTLB indisponível. |
| `tests/cli_test.sh` | Conferir exemplos oficiais e comportamento observável da CLI. |
| `tests/benchmark_test.c` | Conferir carga pequena, ordem, acessos e relógio; implementado. A execução completa é registrada em `verification.md`. |
| `tests/examples_test.py` | Conferir os exemplos na CLI, nos roteiros e no terminal visual; implementado. |

`context/` permanece intacto. Os demais arquivos previstos serão criados somente quando a implementação correspondente for solicitada. A arquitetura pode ser revista diante de evidência, preservando o contrato acadêmico e registrando a decisão.

## 7. Medição e aceite

O modo `bench` parte de uma sessão com `init` e um bloco ativo cobrindo 212 MiB, nas duas versões. A carga reproduz o padrão de `hugetest.c`: 5.000 passagens, escrevendo a cada 4 KiB o valor determinado pelo número da passagem e pelo índice da posição. São 54.272 escritas por passagem e 271.360.000 por repetição; o acesso é feito de modo que o compilador não elimine as escritas. O padrão é fixo, sem geração aleatória. O teste mede **tempo de acesso à região de dados do simulador**, não tempo de análise de comandos ou de desenho do terminal. Por padrão, executa três repetições por modo, alternando a ordem normal/HugeTLB. Informa tamanho lógico e mapeado, tamanho de página observado, passagens, acessos, tempos individuais, mediana e resumo de integridade; o resumo deve coincidir entre os modos. Inicialização, alocação do bloco, preparo dos mapeamentos, materialização das páginas e validação em `smaps` ficam fora do intervalo cronometrado. A quantidade e a ordem dos acessos cronometrados são idênticas. Assim, o teste permanece ligado à implementação do simulador e compara o custo de percorrer sua região física sob os dois tipos de página.

A medição registra tamanho de página observado, kernel, CPU e condições relevantes. Se não houver páginas HugeTLB suficientes, a execução informa a causa e não calcula uma melhoria fictícia. Uma região de 212 MiB requer 106 páginas HugeTLB de 2 MiB; o comentário de `hugetest.c` que sugere reservar 800 páginas é apenas um exemplo de configuração, não requisito do programa. Na inspeção deste ambiente, `/proc/meminfo` informou `HugePages_Total: 0` e `Hugepagesize: 2048 kB`; portanto, a medição HugeTLB depende de reserva externa antes da apresentação. A documentação de uso futura explicará como consultar e preparar esse pool, sem alterar a configuração do sistema como efeito do programa. Não se presume que HugeTLB será mais rápido em todas as cargas; qualquer afirmação de ganho dependerá das medições registradas.

Antes de declarar funcionalidades concluídas, os testes deverão reproduzir os exemplos oficiais de 64 e 32 bytes; escolhas e desempates; falhas sem alteração de estado; coalescência dos dois lados; custos `16/6/6` do exemplo de compactação; IDs e ponteiro após volta, reinício e segundo `init`; erros de roteiro; e preservação dos bytes após `defrag`. A comparação de páginas exige confirmação dos mapeamentos usados e tempos em condições equivalentes. Os resultados executados serão registrados em `docs/verification.md`, sem confundir cobertura planejada com evidência obtida.
