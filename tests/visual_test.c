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

static char *render(const player *current, size_t columns, size_t rows,
                    size_t list_offset, size_t event_offset)
{
    char *buffer = NULL;
    size_t size = 0;
    FILE *output = open_memstream(&buffer, &size);
    assert(output != NULL);
    assert(visual_render(output, current, columns, rows, list_offset, event_offset) == 0);
    assert(fclose(output) == 0);
    return buffer;
}

static size_t line_count(const char *text)
{
    size_t count = 0;
    for (; *text != '\0'; ++text) count += *text == '\n';
    return count;
}

static void check_frame(const char *screen, size_t columns, size_t max_lines)
{
    size_t width = 0;
    for (const unsigned char *cursor = (const unsigned char *)screen; *cursor != '\0'; ++cursor) {
        if (*cursor == '\033' && cursor[1] == '[') {
            cursor += 2;
            while (*cursor != '\0' && *cursor != 'm') ++cursor;
            if (*cursor == '\0') break;
        } else if (*cursor == '\n') {
            assert(width < columns);
            width = 0;
        } else if ((*cursor & 0xc0) != 0x80) {
            ++width;
        }
    }
    assert(line_count(screen) <= max_lines);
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
    char *screen = render(&current, 80, 24, 0, 0);
    assert(strstr(screen, "Passo 0 de 7") && strstr(screen, "Memória ainda não inicializada"));
    free(screen);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0, 0);
    assert(strstr(screen, "Passo 2 de 7") && strstr(screen, "Escala: @0 .. @31"));
    assert(strstr(screen, "ponteiro Next Fit @8"));
    assert(strstr(screen, "Buraco escolhido: @0 +32B"));
    assert(strstr(screen, "Buracos examinados 1/1: @0 +32B"));
    assert(strstr(screen, "id=1") && strstr(screen, "@0 +8B"));
    assert(strstr(screen, "\033[38;5;") && strstr(screen, "Livre: 24 bytes"));
    free(screen);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0, 0);
    assert(strstr(screen, "Buraco final: @0 +8B"));
    free(screen);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0, 0);
    assert(strstr(screen, "Movido id=") && strstr(screen, "Compactação end"));
    free(screen);
    assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0, 0);
    assert(strstr(screen, "Erro: sem espaço contíguo") && strstr(screen, "Passo 7 de 7"));
    free(screen);
    screen = render(&current, 80, 24, 1, 0);
    assert(strstr(screen, "id=3") && strstr(screen, "livre @"));
    free(screen);
    screen = render(&current, 20, 10, 0, 0);
    assert(strstr(screen, "Terminal pequeno"));
    free(screen);
    assert(player_dispose(&current).model_status == MODEL_OK);

    player_init(&current, PAGE_MODE_NORMAL);
    file = script_file("init 1000\nalloc 1 first\nalloc 1 first\nfreeid 1\n");
    assert(player_load_script(&current, file).status == COMMAND_PARSE_OK);
    fclose(file);
    for (size_t i = 0; i < 4; ++i) assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 100, 30, 1, 0);
    assert(strstr(screen, "[*"));
    assert(strstr(screen, "id=2 @1 +1B"));
    check_frame(screen, 100, 26);
    free(screen);
    assert(player_back(&current).status == PLAYER_OK);
    screen = render(&current, 100, 30, 1, 0);
    assert(strstr(screen, "id=2 @1 +1B"));
    free(screen);
    assert(player_restart(&current).status == PLAYER_OK);
    screen = render(&current, 100, 30, 0, 0);
    assert(strstr(screen, "Memória ainda não inicializada"));
    free(screen);
    assert(player_dispose(&current).model_status == MODEL_OK);

    player_init(&current, PAGE_MODE_NORMAL);
    file = tmpfile();
    assert(file != NULL);
    assert(fputs("init 100\n", file) >= 0);
    for (size_t i = 0; i < 20; ++i) assert(fputs("alloc 1 first\n", file) >= 0);
    for (size_t id = 2; id < 20; id += 2) assert(fprintf(file, "freeid %zu\n", id) > 0);
    assert(fputs("defrag end\n", file) >= 0);
    rewind(file);
    assert(player_load_script(&current, file).status == COMMAND_PARSE_OK);
    fclose(file);
    for (size_t i = 0; i < 31; ++i) assert(player_advance(&current).status == PLAYER_OK);
    screen = render(&current, 80, 24, 0, 0);
    assert(strstr(screen, "Passo 31 de 31") && strstr(screen, "Compactação end"));
    assert(strstr(screen, "Evento 1/10 (u/d): Movido"));
    check_frame(screen, 80, 20);
    free(screen);
    screen = render(&current, 80, 24, 0, 9);
    assert(strstr(screen, "Evento 10/10 (u/d): Movido"));
    check_frame(screen, 80, 20);
    free(screen);
    screen = render(&current, 40, 16, 0, 9);
    assert(strstr(screen, "Evento 10/10"));
    check_frame(screen, 40, 13);
    free(screen);
    assert(player_dispose(&current).model_status == MODEL_OK);
    puts("US-20: mapa visual, escala, destaques e redimensionamento válidos");
    return 0;
}
