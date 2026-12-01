#define _POSIX_C_SOURCE 200809L
#include "presentation/visual.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *script_file(const char *text)
{
    FILE *file = tmpfile();
    assert(file != NULL && fputs(text, file) >= 0);
    rewind(file);
    return file;
}

static char *render(const player *current, size_t columns, size_t rows, size_t offset)
{
    char *buffer = NULL;
    size_t size = 0;
    FILE *output = open_memstream(&buffer, &size);
    assert(output != NULL);
    assert(visual_render(output, current, columns, rows, offset) == 0);
    assert(fclose(output) == 0);
    return buffer;
}

int main(void)
{
    double interval = 0;
    assert(visual_parse_interval("0,5", &interval) == 0 && interval == 0.5);
    assert(visual_parse_interval("0.5", &interval) == 0 && interval == 0.5);
    assert(visual_parse_interval(" 2 ", &interval) == 0 && interval == 2.0);
    assert(visual_parse_interval("0", &interval) != 0);
    assert(visual_parse_interval("-1", &interval) != 0);
    assert(visual_parse_interval("abc", &interval) != 0);
    assert(visual_parse_interval("0,0", &interval) != 0);
    assert(visual_parse_interval("1e2", &interval) != 0);
    assert(visual_parse_interval("1,2.3", &interval) != 0);
    player current;
    player_init(&current, PAGE_MODE_NORMAL);
    FILE *file = script_file("init 32\nalloc 8 next\nalloc 8 next\nfreeid 1\n"
                             "alloc 4 next\ndefrag end\nalloc 40 first\n");
    assert(player_load_script(&current, file).status == COMMAND_PARSE_OK);
    fclose(file);
    char *screen = render(&current, 80, 24, 0);
    assert(strstr(screen, "Passo 0 de 7") && strstr(screen, "Memória ainda não inicializada"));
    free(screen);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0);
    assert(strstr(screen, "Passo 2 de 7") && strstr(screen, "Escala: @0 .. @31"));
    assert(strstr(screen, "ponteiro Next Fit @8"));
    assert(strstr(screen, "Buraco escolhido: @0 +32B"));
    assert(strstr(screen, "Buracos examinados: @0 +32B"));
    assert(strstr(screen, "id=1") && strstr(screen, "@0 +8B"));
    assert(strstr(screen, "\033[38;5;") && strstr(screen, "Livre: 24 bytes"));
    free(screen);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0);
    assert(strstr(screen, "Buraco final: @0 +8B"));
    free(screen);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0);
    assert(strstr(screen, "Movido id=") && strstr(screen, "Compactação end"));
    free(screen);
    assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0);
    assert(strstr(screen, "Erro: sem espaço contíguo") && strstr(screen, "Passo 7 de 7"));
    free(screen);
    screen = render(&current, 80, 24, 1);
    assert(strstr(screen, "id=3") && strstr(screen, "livre @"));
    free(screen);
    screen = render(&current, 20, 10, 0);
    assert(strstr(screen, "Terminal pequeno"));
    free(screen);
    assert(player_dispose(&current).model_status == MODEL_OK);
    puts("US-20: mapa visual, escala, destaques e redimensionamento válidos");
    return 0;
}
