#!/bin/sh
# Verifica o ambiente e executa a demonstração sem alterar a reserva do kernel.
set -eu

demo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$demo_root"

if [ ! -r /proc/meminfo ]; then
    echo "Erro: /proc/meminfo indisponível; não é possível verificar HugeTLB." >&2
    exit 1
fi
demo_page_kib=$(awk '$1 == "Hugepagesize:" { print $2; exit }' /proc/meminfo)
demo_free=$(awk '$1 == "HugePages_Free:" { print $2; exit }' /proc/meminfo)
demo_reserved=$(awk '$1 == "HugePages_Rsvd:" { print $2; exit }' /proc/meminfo)
if [ "$demo_page_kib" != 2048 ] || [ -z "$demo_free" ] ||
   [ -z "$demo_reserved" ] || [ $((demo_free - demo_reserved)) -lt 106 ]; then
    echo "Erro: a carga de 212 MiB exige 106 páginas HugeTLB livres de 2 MiB." >&2
    echo "Observado: Hugepagesize=${demo_page_kib:-indisponível} kB; HugePages_Free=${demo_free:-indisponível}; HugePages_Rsvd=${demo_reserved:-indisponível}." >&2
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
