# Simulador de alocação de memória

Projeto em C17 para Linux. A base de compilação, `init`, First/Best/Worst/Next Fit,
liberação por ID ou endereço, mapa lógico e estatísticas estão implementados
no núcleo em `src/core/`.
O executável ainda oferece apenas `--help`; os comandos interativos pertencem
às histórias de CLI posteriores.

A região de dados normal está disponível em `src/platform/page_region.[ch]`.
Ela usa `mmap`, solicita ausência de THP e limita leituras e escritas ao tamanho
lógico. O mapeamento HugeTLB e sua integração à sessão serão adicionados nas
histórias seguintes.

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
