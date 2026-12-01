# Simulador de alocação de memória

Projeto em C17 para Linux. A base de compilação, `init` e First Fit estão
implementados no núcleo em `src/core/`. O executável ainda oferece apenas
`--help`; os comandos interativos pertencem às histórias de CLI posteriores.

```sh
make
make test
./build/memory_sim --help
make clean
```

`CC`, `CPPFLAGS`, `CFLAGS`, `LDFLAGS` e `LDLIBS` podem ser ajustados na chamada
do Make. O alvo `test` verifica a entrada mínima e exercita `init` e First Fit
por testes diretos em C, incluindo falhas de alocação simuladas.
