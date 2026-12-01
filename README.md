# Simulador de alocação de memória

Projeto em C17 para Linux. A base de compilação e o estado lógico estão prontos;
as operações do simulador e os modos de página serão incorporados por etapas.

```sh
make
make test
./build/memory_sim --help
make clean
```

`CC`, `CPPFLAGS`, `CFLAGS`, `LDFLAGS` e `LDLIBS` podem ser ajustados na chamada
do Make. O alvo `test` verifica a entrada mínima e o estado lógico por testes
diretos em C.
