#!/bin/sh
set -eu

binary=./build/memory_sim

official=$(printf 'init 64\nalloc 10 first\nalloc 8 first\nfreeid 2\nalloc 6 best\nshow\nstats\n' | "$binary" cli)
printf '%s\n' "$official" | grep -F '[################................................................]' >/dev/null
printf '%s\n' "$official" | grep -F '[1111111111333333................................................]' >/dev/null
printf '%s\n' "$official" | grep -F 'Blocos ativos: [id=1] @0 +10B (usado=10B) | [id=3] @10 +6B (usado=6B)' >/dev/null
printf '%s\n' "$official" | grep -F 'Ocupado: 16 bytes | Livre: 48 bytes' >/dev/null
printf '%s\n' "$official" | grep -F 'Buracos (fragmentação externa): 1' >/dev/null
printf '%s\n' "$official" | grep -F 'Uso efetivo: 25.00%' >/dev/null

recovery=$(printf 'show\nalloc 1 first\ninit 8\nalloc 8 first\nalloc 1 next\ndefrag end\nshow\nalloc 2 nope\nstats\n' | "$binary" --pages normal cli)
printf '%s\n' "$recovery" | grep -F 'Erro: inicialize a memória' >/dev/null
printf '%s\n' "$recovery" | grep -F 'Erro: sem espaço contíguo para 1 bytes (livre total: 0, maior buraco: 0)' >/dev/null
printf '%s\n' "$recovery" | grep -F 'Compactação end: 0 blocos movidos, 0 bytes deslocados' >/dev/null
printf '%s\n' "$recovery" | grep -F '[########]' >/dev/null
printf '%s\n' "$recovery" | grep -F 'Erro: algoritmo desconhecido' >/dev/null

many=$(
    printf 'init 128\n'
    count=0
    while [ "$count" -lt 10 ]; do
        printf 'alloc 1 first\n'
        count=$((count + 1))
    done
    printf 'show\n'
    )
wide=$(printf '%s' "$many" | "$binary" cli)
printf '%s\n' "$wide" | grep -F '[id=10] @9 +1B' >/dev/null
printf '%s\n' "$wide" | awk '/^\[/ { if (length($0) > 66) exit 1 }'

printf 'US-17: mapa, métricas e continuidade da CLI válidos\n'
