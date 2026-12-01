# Cada opção recria o mesmo estado do exemplo oficial de 64 bytes.
# Antes do defrag: id=1 @0 +10B; id=3 @18 +6B; dois buracos.
init 64
alloc 10 first
alloc 8 first
alloc 6 first
freeid 2
defrag init
show
stats

init 64
alloc 10 first
alloc 8 first
alloc 6 first
freeid 2
defrag end
show
stats

init 64
alloc 10 first
alloc 8 first
alloc 6 first
freeid 2
defrag opt
show
stats

# Fragmentação, erro sem mutação e coalescência dos dois lados.
init 24
alloc 8 first
alloc 8 first
alloc 8 first
freeid 1
freeid 3
alloc 12 first
freeid 2
show
stats
