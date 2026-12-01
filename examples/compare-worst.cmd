# Altere somente o algoritmo da última alocação de 4 bytes para comparar.
# Antes dela: buracos @0 +7B, @12 +5B, @22 +9B e @36 +4B.
# Ponteiro Next Fit: @12.
init 40
alloc 7 first
alloc 5 first
alloc 5 first
alloc 5 first
alloc 9 first
alloc 5 first
alloc 4 first
freeid 2
alloc 5 first
freeid 1
freeid 3
freeid 5
freeid 7
alloc 4 worst
alloc 10 first
defrag opt
show
stats
