#!/bin/sh
set -eu

binary=./build/memory_sim
directory=$(mktemp -d)
trap 'rm -rf "$directory"' EXIT HUP INT TERM

cat > "$directory/nextfit.cmd" <<'EOF'
# exemplo do Next Fit com memória lógica
init 32
alloc 8 next
alloc 8 next
alloc 8 next
freeid 1
alloc 4 next
alloc 6 next
show
stats
EOF
"$binary" run "$directory/nextfit.cmd" > "$directory/run.out"
"$binary" cli < "$directory/nextfit.cmd" > "$directory/cli.out"
cmp "$directory/run.out" "$directory/cli.out"
grep -F 'Bloco id=5 alocado em @0 +6B' "$directory/run.out" >/dev/null
grep -F 'Ocupado: 26 bytes | Livre: 6 bytes' "$directory/run.out" >/dev/null
grep -F 'Uso efetivo: 81.25%' "$directory/run.out" >/dev/null

cat > "$directory/runtime.cmd" <<'EOF'
alloc 1 first
init 8
alloc 5 first
alloc 5 best
freeid 99
alloc 3 next
show
EOF
"$binary" --pages normal run "$directory/runtime.cmd" > "$directory/runtime.out"
grep -F 'Linha 1: Erro: inicialize a memória' "$directory/runtime.out" >/dev/null
grep -F 'Linha 4: Erro: sem espaço contíguo para 5 bytes (livre total: 3, maior buraco: 3)' "$directory/runtime.out" >/dev/null
grep -F 'Linha 5: Erro: ID 99 não está alocado' "$directory/runtime.out" >/dev/null
grep -F '[########]' "$directory/runtime.out" >/dev/null

cat > "$directory/syntax.cmd" <<'EOF'
init 8
alloc 4 first
show
alloc 1 bogus
EOF
if "$binary" run "$directory/syntax.cmd" > "$directory/syntax.out"; then
    exit 1
fi
grep -F 'Linha 4: Erro: algoritmo desconhecido' "$directory/syntax.out" >/dev/null
if grep -F 'Memória inicializada' "$directory/syntax.out" >/dev/null; then
    exit 1
fi

if "$binary" run "$directory/missing.cmd" > "$directory/missing.out"; then
    exit 1
fi
grep -F 'não foi possível ler o roteiro' "$directory/missing.out" >/dev/null

if "$binary" run "$directory" > "$directory/unreadable.out"; then
    exit 1
fi
grep -F 'não foi possível ler o roteiro' "$directory/unreadable.out" >/dev/null

printf 'init 8\nshow\n\377\n' > "$directory/invalid-utf8.cmd"
if "$binary" run "$directory/invalid-utf8.cmd" > "$directory/encoding.out"; then
    exit 1
fi
grep -F 'Linha 3: Erro: codificação UTF-8 inválida' "$directory/encoding.out" >/dev/null
if grep -F 'Memória inicializada' "$directory/encoding.out" >/dev/null; then
    exit 1
fi

printf 'init 8\nshow\000\n' > "$directory/invalid-nul.cmd"
if "$binary" run "$directory/invalid-nul.cmd" > "$directory/nul.out"; then
    exit 1
fi
grep -F 'Linha 2: Erro: codificação UTF-8 inválida' "$directory/nul.out" >/dev/null

printf 'init 1\nshow\n' > "$directory/huge.cmd"
if grep -Eq '^HugePages_Total:[[:space:]]+0$' /proc/meminfo; then
    "$binary" --pages huge run "$directory/huge.cmd" > "$directory/huge.out"
    grep -F 'HugeTLB de 2 MiB indisponível' "$directory/huge.out" >/dev/null
    grep -F 'Linha 2: Erro: inicialize a memória' "$directory/huge.out" >/dev/null
fi

if "$binary" --pages outro run "$directory/nextfit.cmd" > "$directory/mode.out" 2>&1; then
    exit 1
fi
grep -F 'modo de página desconhecido' "$directory/mode.out" >/dev/null

printf 'US-18: roteiros válidos, erros e validação integral conferidos\n'
