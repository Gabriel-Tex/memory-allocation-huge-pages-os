# Decisões de implementação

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
dessa faixa ficará no parser da US-15.
