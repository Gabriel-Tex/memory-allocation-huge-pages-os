#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        puts("Uso: memory_sim --help");
        puts("Os comandos do simulador serão adicionados nas próximas histórias.");
        return 0;
    }
    fputs("Uso: memory_sim --help\n", stderr);
    return 2;
}
