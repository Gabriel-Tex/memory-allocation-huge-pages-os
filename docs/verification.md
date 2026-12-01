# Verificação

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
