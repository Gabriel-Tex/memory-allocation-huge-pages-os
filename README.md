# Simulador de alocação de memória

Projeto em C17 para Linux. A base de compilação está pronta; as operações do
simulador e os modos de página serão incorporados por etapas.

```sh
make
make test
./build/memory_sim --help
make clean
```

`CC`, `CPPFLAGS`, `CFLAGS`, `LDFLAGS` e `LDLIBS` podem ser ajustados na chamada
do Make. O alvo `test` executa, nesta etapa, apenas um teste de inicialização do
executável.
