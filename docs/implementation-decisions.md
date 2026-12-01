# Decisões de implementação

## US-01 — Base de construção

O Makefile usa regras por padrão e dependências geradas pelo compilador. Aceita
configuração de compilador e flags por variáveis usuais do Make. O executável
inicial oferece somente `--help`; as operações serão adicionadas em histórias
posteriores, sem antecipar contratos de CLI ou mapeamento Linux.
