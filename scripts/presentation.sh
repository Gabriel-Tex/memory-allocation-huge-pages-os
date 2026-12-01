#!/bin/sh
# Verifica o ambiente e executa a demonstração sem alterar a reserva do kernel.
set -eu

demo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$demo_root"

demo_pool=/sys/kernel/mm/hugepages/hugepages-2048kB
if [ ! -r "$demo_pool/free_hugepages" ] ||
   [ ! -r "$demo_pool/resv_hugepages" ]; then
    echo "Erro: pool HugeTLB de 2 MiB indisponível em $demo_pool." >&2
    exit 1
fi
demo_free=$(cat "$demo_pool/free_hugepages")
demo_reserved=$(cat "$demo_pool/resv_hugepages")
if [ -z "$demo_free" ] || [ -z "$demo_reserved" ] ||
   [ $((demo_free - demo_reserved)) -lt 106 ]; then
    echo "Erro: a carga de 212 MiB exige 106 páginas HugeTLB livres de 2 MiB." >&2
    echo "Observado no pool de 2 MiB: livres=${demo_free:-indisponível}; reservadas=${demo_reserved:-indisponível}." >&2
    echo "Prepare o pool no ambiente antes da apresentação; este roteiro não o modifica." >&2
    exit 1
fi

demo_tmp=$(mktemp -d)
trap 'rm -rf "$demo_tmp"' EXIT HUP INT TERM

echo "Verificando o projeto com o pool HugeTLB disponível..."
if ! make test >"$demo_tmp/test.log" 2>&1; then
    cat "$demo_tmp/test.log"
    echo "Erro: a suíte falhou; demonstração interrompida." >&2
    exit 1
fi
cat "$demo_tmp/test.log"
if ! grep -Fq 'US-28: histórico, compactação e dados equivalentes nos dois modos' "$demo_tmp/test.log" ||
   ! grep -Fq 'US-24: HugeTLB reproduziu todos os roteiros' "$demo_tmp/test.log"; then
    echo "Erro: a suíte não confirmou a rota HugeTLB de histórico e roteiros." >&2
    exit 1
fi

for demo_script in examples/*.cmd; do
    ./build/memory_sim --pages normal run "$demo_script" >"$demo_tmp/normal.txt"
    ./build/memory_sim --pages huge run "$demo_script" >"$demo_tmp/huge.txt"
    if ! cmp -s "$demo_tmp/normal.txt" "$demo_tmp/huge.txt"; then
        echo "Erro: resultados diferentes entre modos em $demo_script." >&2
        exit 1
    fi
    echo "Roteiro equivalente: $demo_script"
done

echo "Medindo a mesma carga nos dois mapeamentos..."
./build/memory_sim bench
