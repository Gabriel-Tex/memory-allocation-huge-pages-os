# Simulador de alocação de memória

Projeto em C17 para Linux. A base de compilação, `init`, First/Best/Worst/Next Fit,
liberação por ID ou endereço, mapa lógico e estatísticas estão implementados
no núcleo em `src/core/`.
`defrag end`, `defrag init` e `defrag opt` estão implementados no núcleo lógico, com
relatório de blocos movidos e bytes deslocados. A movimentação dos bytes na
sessão pertence à US-14.
O executável ainda oferece apenas `--help`; os comandos interativos pertencem
às histórias de CLI posteriores.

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
make clean
```

`CC`, `CPPFLAGS`, `CFLAGS`, `LDFLAGS` e `LDLIBS` podem ser ajustados na chamada
do Make. O alvo `test` verifica a entrada mínima e exercita `init`, as quatro
políticas de alocação, liberação e consultas por testes diretos em C, incluindo
falhas de alocação simuladas.
