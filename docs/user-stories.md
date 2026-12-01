# Histórias de usuário — simulador de alocação de memória em C

**Estado do backlog:** US-01 a US-08, US-11 a US-13 e US-15 a US-19 e US-21 concluídas nos critérios já verificados; US-20 está implementada, mas a legibilidade completa do mapa e dos quadros densos está pendente. US-09, US-10, US-14 e US-22 a US-25 aguardam verificação de sucesso em HugeTLB. US-26 a US-28 foram planejadas nesta revisão. A medição normal da US-23 e a conferência da entrega da US-25 estão registradas em `docs/verification.md`. A numeração indica uma ordem recomendada de implementação; épicos com pré-requisitos satisfeitos podem avançar em paralelo.

## Objetivo, fontes e regras de conclusão

O trabalho prático em `context/descfinal02.pdf` pede reescrever com Huge Pages o simulador do segundo trabalho teórico, elaborar um teste e imprimir os tempos normal e com Huge Pages. O contrato funcional da reescrita vem do enunciado do simulador em `context/simulador-de-alocacao-de-memoria.zip`; a organização planejada está em [architecture.md](architecture.md). O primeiro trabalho prático fornece referência de desenvolvimento em C, mas seus processos, clientes, threads e escalonador não são requisitos deste projeto. `context/classroom-notes/hugetest.c` orienta a carga de medição, sem substituir os enunciados.

Uma história só muda de **planejada** para **concluída** quando seus critérios observáveis forem verificados em C no Linux, incluindo casos de erro relevantes. O registro de conclusão deve indicar teste, comando ou inspeção executados e resultado em `docs/verification.md`; uso e decisões afetados devem ser atualizados no README e nos documentos de arquitetura e decisões. Nenhum critério abaixo representa evidência já obtida. Requisitos do enunciado prevalecem sobre uma decisão arquitetural revisável.

| Ordem | Épico | Entrega principal | Dependência entre épicos |
| --- | --- | --- | --- |
| E1 | Base do simulador | Construção, estado lógico e operações fundamentais | Nenhuma |
| E2 | Região de memória Linux | Páginas normais, HugeTLB e conteúdo físico | US-02; pode avançar em paralelo com o restante de E1 |
| E3 | Compactação | Três políticas e movimentação de dados | E1; a movimentação física usa E2 |
| E4 | Comandos e CLI | Parser, sessão, consultas e roteiros | E1–E3 |
| E5 | Visualização | Histórico e terminal passo a passo | E4 |
| E6 | Comparação de desempenho | Verificação de páginas e tempos comparáveis | E2 e sessão de E4; independente de E5 |
| E7 | Aceite e entrega | Exemplos oficiais, documentação e demonstração | E1–E6 |

## E1 — Base do simulador

### US-01 — Construir e executar o projeto

**Descrição:** Como estudante, quero compilar um executável C no Linux por um comando conhecido, para desenvolver e testar os módulos de forma reproduzível.

**Pré-requisitos:** nenhum. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Preparar `Makefile`, entrada mínima e diretórios previstos. 2. Compilar em C17 com avisos habilitados e alvos de teste e limpeza. 3. Configurar `.gitignore` sem excluir material de entrega.

**Critérios de aceite:**

- `make` produz `build/memory_sim`; `make clean` remove apenas artefatos gerados.
- Compilação aceita configuração usual de compilador e flags pelo Make; código próprio compila sem avisos novos com `-Wall -Wextra -Wpedantic`.
- Fontes, testes, exemplos, documentos e `context/` não são ignorados; binários, caches e saídas temporárias são.

### US-02 — Inicializar e preservar um estado lógico válido

**Descrição:** Como usuário do simulador, quero criar ou reiniciar uma memória de tamanho escolhido, para começar uma sequência de alocações com estado conhecido.

**Pré-requisitos:** US-01. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Definir bloco, estado e invariantes. 2. Implementar `init` e cópia/restauração de estado. 3. Testar limites e falhas sem alteração do estado anterior.

**Critérios de aceite:**

- `init 64` cria um único buraco `@0 +64B`, próximo ID 1 e ponteiro Next Fit `@0`; outro `init` redefine os três.
- Blocos têm tamanho positivo, cobrem exatamente `[0, total_size)`, não se sobrepõem e não deixam buracos livres adjacentes.
- Tamanho zero, negativo, não representável ou falha de preparação não publica estado parcial; antes do primeiro `init`, consultas e operações informam ausência de memória.

### US-03 — Alocar com First Fit e emitir IDs

**Descrição:** Como usuário, quero alocar pelo primeiro buraco suficiente, para observar divisão de buracos e identidade dos blocos.

**Pré-requisitos:** US-02. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Selecionar o primeiro buraco em ordem de endereço. 2. Criar bloco ocupado e eventual sobra. 3. Produzir resultado com buracos examinados e validar a transição.

**Critérios de aceite:**

- `init 64; alloc 10 first; alloc 8 first` produz IDs 1 e 2 em `@0` e `@10`, com buraco `@18 +46B`.
- Encaixe exato não cria bloco de tamanho zero; alocação bem-sucedida atualiza o ponteiro para o fim do novo bloco.
- Pedido sem espaço preserva blocos, ID seguinte e ponteiro, e informa exatamente `Erro: sem espaço contíguo para <N> bytes (livre total: X, maior buraco: Y)` com valores corretos.

### US-04 — Liberar por ID ou endereço e unir buracos

**Descrição:** Como usuário, quero liberar um bloco pelo ID ou por seu endereço inicial, para reutilizar memória e observar coalescência.

**Pré-requisitos:** US-03. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Localizar somente blocos ocupados ativos. 2. Aplicar a mesma transição para `freeid` e `freeaddr`. 3. Unir vizinhos livres e registrar os intervalos unidos.

**Critérios de aceite:**

- Liberar pelo ID ou pelo início do mesmo bloco produz estado equivalente; endereço interno, livre ou inexistente é rejeitado sem mutação.
- Coalescência funciona à esquerda, à direita e nos dois lados; dois buracos livres nunca permanecem adjacentes.
- Liberação não reutiliza IDs nem altera o ponteiro Next Fit; resultado identifica bloco liberado e buraco final.

### US-05 — Escolher Best Fit e Worst Fit

**Descrição:** Como usuário, quero comparar os menores e maiores buracos suficientes, para entender o efeito das políticas de escolha.

**Pré-requisitos:** US-03 e US-04. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Percorrer todos os buracos livres. 2. Selecionar menor ou maior buraco suficiente. 3. Registrar a busca e testar empates.

**Critérios de aceite:**

- Best Fit escolhe o menor buraco suficiente; Worst Fit escolhe o maior; empate usa menor endereço.
- Resultado registra todos os buracos examinados na ordem de endereço; alocação ocorre no início do escolhido.
- Falha por fragmentação mantém estado e informa livre total e maior buraco, mesmo quando o livre total excede o pedido.

### US-06 — Alocar com Next Fit circular

**Descrição:** Como usuário, quero iniciar a busca após a última alocação, para comparar Next Fit às outras estratégias.

**Pré-requisitos:** US-03 e US-04. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Partir do primeiro buraco cujo fim excede o ponteiro. 2. Examinar buracos circularmente, uma vez cada. 3. Atualizar ponteiro apenas após sucesso.

**Critérios de aceite:**

- O roteiro oficial de 32 bytes escolhe `id=4 @24 +4B` e depois `id=5 @0 +6B`, terminando com ponteiro `@6`.
- Ponteiro dentro de um buraco faz o buraco inteiro ser examinado e a alocação começar no início; ponteiro igual ao tamanho total provoca volta para `@0`.
- `free`, erro e alocação sem espaço não movem o ponteiro; alocação bem-sucedida com qualquer algoritmo o atualiza.

### US-07 — Consultar mapa lógico e estatísticas

**Descrição:** Como usuário, quero consultar uso e fragmentação, para interpretar o efeito de cada operação sem alterar a memória.

**Pré-requisitos:** US-02–US-06. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Expor estado somente para leitura. 2. Calcular métricas a partir dos blocos. 3. Testar memória vazia, cheia e fragmentada.

**Critérios de aceite:**

- `stats` informa total, ocupado, livre, quantidade de buracos, maior buraco e percentual de uso; a soma ocupado + livre equivale ao total lógico.
- O estado final do exemplo Next Fit informa 26 B ocupados, 6 B livres, dois buracos, maior buraco 4 B e uso 81,25%.
- `show` e `stats` não alteram ID, ponteiro ou blocos; páginas físicas excedentes por arredondamento não entram nas métricas.

## E2 — Região de memória Linux

### US-08 — Reservar região normal de dados

**Descrição:** Como usuário, quero executar o simulador com páginas normais, para ter uma versão de referência funcional.

**Pré-requisitos:** US-02. **Estado:** concluída. Região e seleção `--pages normal` verificadas em `docs/verification.md`.

**Passos:** 1. Mapear a região anônima para o tamanho lógico arredondado. 2. Solicitar ausência de THP e materializar páginas. 3. Encapsular leitura, escrita e liberação com limites.

**Critérios de aceite:**

- `--pages normal` usa região mapeada válida e acessos limitados ao tamanho lógico; o padrão da CLI é `normal`.
- Erro de tamanho, overflow, mapeamento ou preparo é reportado sem acessar `MAP_FAILED` e sem divulgar estado parcialmente inicializado.
- A comparação só rotula a base como páginas de 4 KiB se o tamanho observado confirmar esse valor.

### US-09 — Reservar região HugeTLB de 2 MiB

**Descrição:** Como usuário, quero executar o mesmo simulador com HugeTLB explícito, para medir o efeito das páginas grandes.

**Pré-requisitos:** US-08 para a interface comum de região. **Estado:** implementada; verificação de sucesso pendente por falta de páginas reservadas. Evidência em `docs/verification.md`.

**Passos:** 1. Mapear com `MAP_HUGETLB` e seleção de 2 MiB. 2. Tratar reserva, permissão e falta de suporte. 3. Materializar e liberar a região.

**Critérios de aceite:**

- `--pages huge` seleciona HugeTLB de 2 MiB; tamanho mapeado é múltiplo de 2 MiB sem alterar tamanho lógico ou posições dos blocos.
- Falta de páginas, permissão ou suporte gera diagnóstico e status de erro; não ocorre troca silenciosa para páginas normais.
- Com pool disponível, uma operação equivalente nos dois modos produz os mesmos blocos e estatísticas lógicas; sem pool, o teste de erro continua verificável.

### US-10 — Manter conteúdo físico consistente nas operações

**Descrição:** Como usuário, quero que blocos ativos tenham bytes reais na região mapeada, para que o uso de Huge Pages não seja apenas uma etiqueta sobre metadados.

**Pré-requisitos:** US-03, US-04, US-08 e US-09. **Estado:** implementada; equivalência física entre modos pendente por falta de páginas HugeTLB. Evidência em `docs/verification.md`.

**Passos:** 1. Integrar a região à sessão. 2. Inicializar cada novo bloco com padrão determinístico de ID e deslocamento. 3. Confirmar o estado lógico somente após a preparação física bem-sucedida.

**Critérios de aceite:**

- `alloc` escreve somente dentro do bloco concedido; `free` torna seus bytes indisponíveis logicamente e uma nova alocação sobrescreve toda a área recebida.
- `init` prepara uma nova região antes de descartar a antiga; falha de novo mapeamento preserva o estado anterior.
- Estado lógico e dados de blocos ativos são equivalentes nos modos normal e HugeTLB; erros não deixam transição lógica publicada pela metade.

## E3 — Compactação

### US-11 — Compactar com buraco no fim

**Descrição:** Como usuário, quero `defrag end`, para reunir os blocos ocupados no início e eliminar buracos intermediários.

**Pré-requisitos:** US-04. **Estado:** concluída. Núcleo lógico e dados ativos verificados em `docs/verification.md`.

**Passos:** 1. Calcular destinos em ordem de endereço. 2. Preservar ID, tamanho e ordem. 3. Relatar movimentos e zerar ponteiro.

**Critérios de aceite:**

- No exemplo de 64 B do enunciado, `end` move somente ID 3 para `@10`, com 1 bloco e 6 B deslocados.
- Estado vazio, cheio ou já compacto não cria buraco de tamanho zero; ponteiro volta a `@0` mesmo sem movimento.
- `freeaddr` reconhece o endereço novo de um bloco movido e rejeita o endereço antigo quando não iniciar bloco ativo.

### US-12 — Compactar com buraco no início

**Descrição:** Como usuário, quero `defrag init`, para observar a alternativa que agrupa os ocupados no fim.

**Pré-requisitos:** US-11 para o cálculo compartilhado de destinos. **Estado:** concluída. Núcleo lógico e dados ativos verificados em `docs/verification.md`.

**Passos:** 1. Calcular o layout com todos os ocupados à direita. 2. Reusar a contagem de movimentos e validação. 3. Conferir casos de borda.

**Critérios de aceite:**

- No exemplo oficial de 64 B, IDs 1 e 3 terminam em `@48` e `@58`, com 2 blocos e 16 B deslocados.
- Ordem, tamanhos e IDs são preservados; há no máximo um buraco e o ponteiro volta a `@0`.
- Memória vazia, cheia ou já no layout `init` permanece válida sem movimento fictício.

### US-13 — Compactar pelo menor custo

**Descrição:** Como usuário, quero `defrag opt`, para obter um único buraco movendo o menor número de bytes.

**Pré-requisitos:** US-11 e US-12. **Estado:** concluída. Núcleo lógico e dados ativos verificados em `docs/verification.md`.

**Passos:** 1. Avaliar cortes `k` de zero ao número de blocos ativos. 2. Somar tamanhos somente de blocos cujo início muda. 3. Desempatar pelo maior `k`.

**Critérios de aceite:**

- O exemplo oficial escolhe `k=2`, move ID 3 para `@10` e relata 1 bloco e 6 B, vencendo o empate com `k=1`.
- Um corte intermediário pode preservar um buraco já único com custo zero; estado vazio ou cheio permanece válido.
- O resultado informa corte, origens, destinos e custo; ponteiro Next Fit volta a `@0`.

### US-14 — Mover dados na compactação

**Descrição:** Como usuário, quero que a compactação mova os dados dos blocos ativos junto com seus metadados, para que o simulador paginado continue consistente.

**Pré-requisitos:** US-10–US-13. **Estado:** implementada e verificada no modo normal; verificação de sucesso em HugeTLB aguarda pool externo. Evidência em `docs/verification.md`.

**Passos:** 1. Preparar layout e movimentos antes da escrita. 2. Mover prefixo à esquerda e sufixo à direita em ordem segura. 3. Conferir dados após cada opção.

**Critérios de aceite:**

- `init`, `end` e `opt` preservam o conteúdo de cada bloco pelo ID e deslocamento, inclusive com intervalos de origem e destino sobrepostos.
- Relatório acadêmico soma tamanhos dos blocos movidos, não distância percorrida nem bytes físicos arredondados.
- Não há alteração lógica publicada em opção inválida ou falha de preparação; estados resultantes mantêm as invariantes.

## E4 — Comandos e CLI

### US-15 — Interpretar comandos e validar roteiros

**Descrição:** Como usuário, quero escrever comandos na sintaxe conhecida do simulador Python, para reutilizar roteiros e exemplos.

**Pré-requisitos:** US-03–US-07 e US-11–US-13 para os tipos de comando. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Analisar os sete comandos e seus argumentos. 2. Ignorar linhas vazias e comentários. 3. Validar um arquivo inteiro antes de entregá-lo à execução.

**Critérios de aceite:**

- `init`, `alloc`, `freeid`, `freeaddr`, `show`, `stats` e `defrag` aceitam a quantidade e os valores sintáticos prescritos; algoritmos e opções desconhecidos são rejeitados.
- Inteiros malformados ou fora da faixa representável geram erro com linha do roteiro, sem truncamento ou overflow.
- Erro sintático em qualquer linha impede o início daquele roteiro; comentários e linhas em branco não geram comandos.

### US-16 — Executar comandos por uma sessão comum

**Descrição:** Como usuário das diferentes interfaces, quero que todas executem os mesmos comandos, para obter resultados idênticos na CLI, no roteiro e no terminal visual.

**Pré-requisitos:** US-10, US-14 e US-15. **Estado:** concluída na API de sessão; apresentação textual pertence às US-17 e US-18. Evidência em `docs/verification.md`.

**Passos:** 1. Despachar comandos tipados ao mesmo simulador. 2. Coordenar estado lógico e região física. 3. Devolver resultados e consultas estruturados.

**Critérios de aceite:**

- A mesma sequência de comandos produz blocos, IDs, ponteiro, métricas e resultados equivalentes por chamada direta e por sessão.
- Erro de execução, como ID inexistente ou falta de espaço, informa motivo e linha quando houver, preserva estado e permite o próximo comando.
- `show` e `stats` não alteram a sessão; sem `init`, há erro claro e nenhum mapeamento implícito.

### US-17 — Exibir mapa e métricas na CLI

**Descrição:** Como usuário do terminal, quero consultar mapa e estatísticas legíveis, para verificar o estado sem abrir a visualização passo a passo.

**Pré-requisitos:** US-07 e US-16. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Formatar o mapa em duas linhas de uso e IDs. 2. Listar blocos ativos e estatísticas. 3. Exibir erros sem encerrar a sessão interativa.

**Critérios de aceite:**

- O exemplo oficial de 64 B mostra IDs 1 e 3 em `@0 +10B` e `@10 +6B`, 16 B ocupados, 48 B livres, um buraco e uso 25,00%.
- O mapa distingue `#` e `.`, mantém IDs completos quando excedem um dígito e limita a largura da saída para memórias grandes sem omitir endereço ou tamanho.
- `cli` aceita vários comandos até fim da entrada; consultas não alteram o estado e erros não derrubam o processo.

### US-18 — Executar arquivos de roteiro pela CLI

**Descrição:** Como usuário, quero executar um arquivo de comandos, para repetir cenários sem digitá-los novamente.

**Pré-requisitos:** US-15–US-17. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Ler arquivo e diagnosticar erro de acesso ou codificação. 2. Validar sintaxe integralmente. 3. Executar em ordem, exibindo resultados com linha de origem.

**Critérios de aceite:**

- `run ARQUIVO` executa o mesmo roteiro que `cli`, inclusive `show` e `stats`, e preserva a ordem dos resultados.
- Arquivo ausente, ilegível, codificação inválida ou erro de sintaxe geram diagnóstico e não executam prefixo do roteiro.
- Erro de operação em uma linha é mostrado e as linhas seguintes continuam; o modo de página escolhido vale por toda a sessão.

## E5 — Visualização passo a passo

### US-19 — Navegar pelo histórico do roteiro

**Descrição:** Como estudante, quero avançar, voltar e reiniciar um roteiro, para comparar estados sem perder IDs ou o ponteiro Next Fit.

**Pré-requisitos:** US-16 e US-18. **Estado:** concluída na API do Player. Evidência em `docs/verification.md`.

**Passos:** 1. Filtrar `show` e `stats` da contagem visual. 2. Guardar estado e resultado de cada passo. 3. Restaurar estado lógico e conteúdo ativo ao voltar ou reiniciar.

**Critérios de aceite:**

- O exemplo Next Fit tem sete passos visuais; passo zero precede `init`, e cada avanço executa exatamente um comando visual.
- Volta restaura blocos, próximo ID, ponteiro e bytes ativos; avanço repetido apresenta o mesmo resultado e rastreio.
- Falha de operação conta como passo sem mudar memória; fim, início e roteiro vazio não ultrapassam seus limites; reiniciar volta ao passo zero.

### US-20 — Mostrar mapa e mudanças no terminal visual

**Descrição:** Como estudante, quero ver todos os blocos e a mudança do passo atual, para entender seleção de buracos, liberação e compactação.

**Pré-requisitos:** US-19. **Estado:** implementada; exemplos básicos verificados, mas o aceite de legibilidade para blocos estreitos e quadros densos depende da US-26. Evidência em `docs/verification.md`.

**Passos:** 1. Desenhar mapa proporcional com escala, cores/IDs e lista navegável. 2. Mostrar comando, passo e métricas. 3. Destacar eventos do resultado estruturado.

**Critérios de aceite:**

- A tela apresenta a memória inteira com escala de endereços, cada bloco com ID, início, tamanho e distinção visual dos buracos; a lista permite inspecionar blocos estreitos.
- O passo destaca bloco alocado/liberado, buraco escolhido, vizinhos unidos e movimentos de `defrag`; em Next Fit mostra o ponteiro e a ordem dos buracos examinados.
- Comando, contador, ocupado, livre, buracos, maior buraco, uso e mensagem de falha permanecem legíveis; redimensionamento e ausência de terminal interativo recebem tratamento claro.

### US-21 — Controlar reprodução e escolher roteiro

**Descrição:** Como estudante, quero abrir um roteiro e controlar sua reprodução automática, para acompanhar operações no ritmo escolhido.

**Pré-requisitos:** US-19 e US-20. **Estado:** concluída. Evidência em `docs/verification.md`.

**Passos:** 1. Ligar avanço, volta, reinício, reproduzir, pausar, abrir arquivo e sair. 2. Validar intervalo decimal positivo. 3. Garantir um único agendamento e cancelamento seguro.

**Critérios de aceite:**

- Intervalo aceita `0,5` ou `0.5`; zero, negativo e valor inválido são rejeitados sem iniciar reprodução.
- Reprodução executa um passo por intervalo e para no fim; avanço/volta manual, reinício, troca de arquivo e saída pausam/cancelam o agendamento.
- Usuário escolhe arquivo na interface; seleção cancelada ou erro de leitura/sintaxe preserva roteiro e passo atuais.

## E6 — Comparação de desempenho

### US-22 — Identificar as páginas efetivamente usadas

**Descrição:** Como estudante, quero comprovar o tipo de página da região medida, para não apresentar uma comparação incorreta.

**Pré-requisitos:** US-08 e US-09. **Estado:** implementada; confirmação real HugeTLB depende de pool externo. Evidência em `docs/verification.md`.

**Passos:** 1. Localizar o mapeamento do simulador em `/proc/self/smaps`. 2. Verificar tamanho de página e indicadores `ht`/`nh`. 3. Distinguir indisponibilidade de resultado válido.

**Critérios de aceite:**

- O relatório só chama a base de 4 KiB quando esse tamanho é observado e só chama a outra região de HugeTLB de 2 MiB quando isso é confirmado.
- Mapeamento não encontrado, dados insuficientes ou diferença de modo impedem afirmar ganho; a causa é impressa.
- O programa não altera `nr_hugepages` nem requer que haja 800 páginas: para 212 MiB bastam 106 páginas de 2 MiB livres para uma região.

### US-23 — Medir e imprimir os tempos normal e HugeTLB

**Descrição:** Como estudante, quero executar o mesmo teste nas duas versões e ver seus tempos, para apresentar uma comparação verificável.

**Pré-requisitos:** US-10, US-16 e US-22. **Estado:** implementada; sucesso e equivalência HugeTLB pendentes de pool externo. Evidência em `docs/verification.md`.

**Passos:** 1. Inicializar e alocar um bloco de 212 MiB em cada modo. 2. Fora da medição, materializar páginas e verificar mapeamentos. 3. Medir três repetições padrão da carga de 5.000 passagens com escrita a cada 4 KiB e alternar a ordem dos modos.

**Critérios de aceite:**

- Cada repetição executa 271.360.000 escritas efetivas nas mesmas posições e na mesma ordem, sem eliminação pelo compilador; o resumo final dos dados coincide nos dois modos.
- A saída mostra tempos individuais e mediana por modo, tamanho lógico/mapeado, página observada, quantidade de acessos e condições relevantes de máquina; ambos os tempos são positivos.
- Falta de HugeTLB ou diferença de carga produz diagnóstico, sem inventar um tempo HugeTLB ou anunciar melhora. Ganho só é afirmado se a medição equivalente o mostrar.

## E7 — Aceite e entrega

### US-24 — Demonstrar os exemplos e comparar políticas

**Descrição:** Como estudante, quero roteiros de referência executáveis, para demonstrar que o simulador segue os exemplos e distingue os algoritmos.

**Pré-requisitos:** US-18 e US-21. **Estado:** implementada; equivalência HugeTLB pendente de pool disponível. Evidência em `docs/verification.md`.

**Passos:** 1. Criar roteiros de 64 B, Next Fit, compactação e comparação. 2. Executá-los por CLI e visualização. 3. Conferir estados e resultados contra os exemplos oficiais.

**Critérios de aceite:**

- Exemplo de 64 B termina com 16 B ocupados e uso 25%; exemplo Next Fit termina com os endereços e métricas da US-06/US-07.
- `defrag init/end/opt` reproduz custos de 16/6/6 B; trocar o algoritmo de uma alocação no mesmo estado mostra escolhas distintas sem alterar os comandos preparatórios.
- Os mesmos roteiros carregam na CLI e no terminal visual; o modo HugeTLB reproduz resultados lógicos idênticos quando há páginas disponíveis.

### US-25 — Entregar programa verificável e documentação coerente

**Descrição:** Como estudante, quero entregar código, testes e instruções suficientes, para compilar, executar e explicar o trabalho na apresentação.

**Pré-requisitos:** US-01–US-24. **Estado:** implementada e verificada em cópia limpa no modo normal; aceite integral pendente das histórias que exigem sucesso HugeTLB. Evidência em `docs/verification.md`.

**Passos:** 1. Executar a suíte e os roteiros em ambiente Linux. 2. Registrar resultados e limitações reais. 3. Atualizar README, arquitetura, decisões, backlog e verificação.

**Critérios de aceite:**

- Cópia limpa do projeto compila e executa CLI, roteiro e terminal visual conforme README; `context/` permanece intacto.
- Testes cobrem sucesso, falhas, limites, retorno de histórico, dados após compactação e indisponibilidade de HugeTLB; resultados executados constam de `docs/verification.md`.
- README explica os dois modos, preparo externo de HugeTLB, carregamento de roteiro e teste; arquitetura e decisões descrevem a implementação real, e somente histórias verificadas são marcadas concluídas.

## E8 — Fechamento da revisão de aderência

### US-26 — Tornar todos os blocos e controles visíveis no terminal

**Descrição:** Como usuário da simulação visual, quero localizar cada bloco e seus endereços mesmo quando ele é menor que uma coluna do mapa, e consultar os controles e as mudanças de passos extensos sem perder o contexto.

**Pré-requisitos:** US-20 e US-21. **Estado:** planejada. A revisão em `docs/verification.md` reproduziu os dois defeitos.

**Passos:** 1. Revisar a representação proporcional e a escala para indicar intervalos ocupados estreitos, sem representar um buraco como ocupado ou vice-versa. 2. Dar navegação ou paginação explícita aos detalhes de blocos e eventos. 3. Limitar o quadro à altura útil do terminal e testar redimensionamento.

**Critérios de aceite:**

- Um roteiro com `init 1000`, duas alocações de 1 B e `freeid 1` identifica o bloco ativo `id=2 @1 +1B` no mapa ou por marca de intervalo com endereço verificável; não exibe um mapa inteiramente livre.
- Em terminal de 80×24, um `defrag` com pelo menos dez movimentos mantém passo, comando, estatísticas, indicação de eventos não visíveis e controles acessíveis; todos os movimentos podem ser consultados sem perder o estado atual.
- O mapa, a lista e os destaques permanecem consistentes após avançar, voltar, reiniciar e redimensionar. Testes verificam o conteúdo e os limites reais do quadro, não apenas a presença de textos em uma saída maior que a tela.

### US-27 — Estabilizar a verificação do terminal visual

**Descrição:** Como estudante, quero que a suíte diferencie uma regressão real de uma corrida do teste em pseudoterminal, para confiar no aceite da visualização e da entrega limpa.

**Pré-requisitos:** US-21 e US-26. **Estado:** planejada. `make test` falhou uma vez esperando o quadro de terminal pequeno e passou na repetição; a causa ainda não foi isolada.

**Passos:** 1. Reproduzir e localizar a origem da falha de redimensionamento. 2. Sincronizar o teste com o quadro e o tamanho efetivos do terminal; corrigir a aplicação caso o defeito seja dela. 3. Executar a suíte repetidamente em cópia limpa.

**Critérios de aceite:**

- O teste de redimensionamento observa, no mesmo processo, o quadro de 20×10 e o retorno a 80×24, sem aceitar texto antigo como evidência de um novo quadro.
- Várias execuções consecutivas de `make test` em cópia limpa passam sem falha intermitente; qualquer correção na aplicação preserva reprodução, histórico e integridade dos dados.
- `docs/verification.md` registra a causa encontrada, o comando usado e os resultados, sem afirmar estabilidade a partir de uma única repetição.

### US-28 — Validar e preparar a demonstração exigida pelo trabalho prático

**Descrição:** Como equipe, queremos apresentar o teste normal e HugeTLB junto com o primeiro trabalho, com tempos reais, código disponível e uma explicação fiel do resultado observado.

**Pré-requisitos:** US-09, US-10, US-14, US-22 a US-27 e disponibilidade externa de páginas HugeTLB. **Estado:** planejada; depende de ambiente de apresentação e do primeiro trabalho, que está fora deste repositório.

**Passos:** 1. Preparar externamente um ambiente com pelo menos 106 páginas HugeTLB de 2 MiB livres para a carga atual. 2. Executar os roteiros e o benchmark em ambos os modos, registrando páginas observadas, integridade, tempos individuais e mediana. 3. Ensaiar a execução conjunta com o primeiro trabalho e manter o código acessível para explicação.

**Critérios de aceite:**

- O modo HugeTLB usa efetivamente páginas de 2 MiB; comandos, estados, IDs, ponteiro e dados ativos coincidem com o modo normal, incluindo compactação e volta.
- A apresentação mostra os tempos reais dos dois modos sob a mesma carga e condições registradas. Só apresenta melhora se a medição a demonstrar; se não houver ganho, registra o resultado e investiga a carga ou o ambiente sem adulterar a comparação.
- O roteiro de demonstração executa no ambiente da apresentação, o primeiro trabalho está disponível para a entrega conjunta e a equipe consegue explicar o mapeamento, o teste e os resultados com o código em mãos. Não se presume nota máxima apenas pela execução dos testes locais.

## Matriz de cobertura dos enunciados

| Exigência | Histórias |
| --- | --- |
| Reescrita em C, estrutura executável e documentação de decisões | US-01, US-02, US-25 |
| Inicialização, First/Best/Worst/Next Fit, IDs, liberação e coalescência | US-02–US-06 |
| `show`, `stats`, mapa e fragmentação externa | US-07, US-17 |
| `defrag init/end/opt`, custo e conteúdo preservado | US-11–US-14 |
| Sintaxe da CLI, roteiros e erros | US-15–US-18 |
| Visualização, seleção de arquivo, avanço, volta, reprodução e reinício | US-19–US-21 |
| Blocos estreitos, eventos extensos e confiabilidade da verificação visual | US-26, US-27 |
| Versões normal e Huge Pages, teste e tempos impressos | US-08–US-10, US-22, US-23 |
| Exemplos oficiais, entrega e apresentação junto com o primeiro trabalho | US-24, US-25, US-28 |

Esta matriz registra a cobertura planejada dos requisitos. Os exemplos oficiais e uma entrega em cópia limpa foram verificados anteriormente; a revisão encontrou pendências visuais e uma falha intermitente da suíte. A conformidade final da comparação depende de uma execução com páginas HugeTLB disponíveis.
