#define _POSIX_C_SOURCE 200809L
#include "visual.h"

#include "text.h"

#include <inttypes.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t visual_resized;

static void visual_resize_signal(int signal_number)
{
    (void)signal_number;
    visual_resized = 1;
}

static size_t visual_address(size_t column, size_t width, size_t total)
{
    return (total / width) * column + ((total % width) * column) / width;
}

static size_t visual_position(size_t address, size_t total, size_t width)
{
    long double scaled = (long double)address * (long double)width / (long double)total;
    return scaled >= (long double)width ? width - 1 : (size_t)scaled;
}

static int visual_line_color(FILE *output, const char *line, size_t columns, uint64_t id)
{
    size_t bytes = 0, width = 0;
    size_t length = strlen(line);
    size_t limit = columns > 2 ? columns - 2 : 0;
    while (bytes < length && line[bytes] != '\n' && width < limit) {
        unsigned char first = (unsigned char)line[bytes];
        size_t unit = first < 0x80 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
        if (unit > length - bytes) break;
        bytes += unit;
        ++width;
    }
    if (id != 0 && fprintf(output, "\033[38;5;%um", (unsigned)(33u + id % 180u)) < 0)
        return -1;
    if (bytes != 0 && fwrite(line, 1, bytes, output) != bytes) return -1;
    if (bytes < length && line[bytes] != '\n' && fputc('~', output) == EOF) return -1;
    if (id != 0 && fputs("\033[0m", output) == EOF) return -1;
    return fputc('\n', output) == EOF ? -1 : 0;
}

static int visual_line(FILE *output, const char *line, size_t columns)
{
    return visual_line_color(output, line, columns, 0);
}

static int visual_format_line(FILE *output, size_t columns, const char *format,
                              size_t value)
{
    char buffer[256];
    int count = snprintf(buffer, sizeof(buffer), format, value);
    return count < 0 || (size_t)count >= sizeof(buffer) ? -1 :
           visual_line(output, buffer, columns);
}

static int visual_map(FILE *output, const model_state *state, size_t columns)
{
    size_t width = columns > 82 ? 80 : columns - 3;
    if (width > state->total_size) width = state->total_size;
    if (visual_format_line(output, columns, "Escala: @0 .. @%zu", state->total_size - 1) != 0)
        return -1;
    if (fputc('[', output) == EOF) return -1;
    size_t block_index = 0;
    for (size_t column = 0; column < width; ++column) {
        size_t address = visual_address(column, width, state->total_size);
        size_t end = visual_address(column + 1, width, state->total_size);
        while (block_index + 1 < state->block_count &&
               address >= state->blocks[block_index].start + state->blocks[block_index].size) {
            ++block_index;
        }
        uint64_t id = state->blocks[block_index].id;
        size_t block_end = state->blocks[block_index].start + state->blocks[block_index].size;
        if (block_end < end) {
            if (fputc('*', output) == EOF) return -1;
        } else if (id != 0) {
            if (fprintf(output, "\033[38;5;%um#\033[0m",
                        (unsigned)(33u + id % 180u)) < 0) return -1;
        } else if (fputc('.', output) == EOF) return -1;
    }
    if (fputs("]\n ", output) == EOF) return -1;
    size_t pointer = visual_position(state->next_fit_cursor, state->total_size, width);
    for (size_t i = 0; i < width; ++i) {
        if (fputc(i == pointer ? '^' : ' ', output) == EOF) return -1;
    }
    if (fputc('\n', output) == EOF) return -1;
    return visual_format_line(output, columns, "ponteiro Next Fit @%zu; *=intervalo misto",
                              state->next_fit_cursor);
}

static size_t visual_event_count(const session_execution_result *result)
{
    if (result == NULL) return 0;
    if (result->kind == COMMAND_ALLOC)
        return result->allocation.examined_count + (result->status == MODEL_OK);
    if ((result->kind == COMMAND_FREE_ID || result->kind == COMMAND_FREE_ADDR) &&
        result->status == MODEL_OK) return result->release.merged_count + 1;
    if (result->kind == COMMAND_DEFRAG && result->status == MODEL_OK)
        return result->compaction.moved_count;
    return 0;
}

static int visual_event_detail(FILE *output, const session_execution_result *result,
                               size_t index, size_t columns)
{
    char buffer[256];
    int count = -1;
    if (result->kind == COMMAND_ALLOC) {
        if (result->status == MODEL_OK && index == 0) {
            model_block hole = result->allocation.chosen_hole;
            count = snprintf(buffer, sizeof(buffer), "Buraco escolhido: @%zu +%zuB",
                             hole.start, hole.size);
        } else {
            size_t examined = index - (result->status == MODEL_OK);
            model_block hole = result->allocation.examined_holes[examined];
            count = snprintf(buffer, sizeof(buffer), "Buracos examinados %zu/%zu: @%zu +%zuB",
                             examined + 1, result->allocation.examined_count,
                             hole.start, hole.size);
        }
    } else if (result->kind == COMMAND_FREE_ID || result->kind == COMMAND_FREE_ADDR) {
        model_block hole = index < result->release.merged_count
                               ? result->release.merged_holes[index] : result->release.final_hole;
        count = snprintf(buffer, sizeof(buffer), "%s: @%zu +%zuB",
                         index < result->release.merged_count ? "Buraco unido" : "Buraco final",
                         hole.start, hole.size);
    } else if (result->kind == COMMAND_DEFRAG) {
        compaction_movement movement = result->compaction.movements[index];
        count = snprintf(buffer, sizeof(buffer), "Movido id=%" PRIu64 ": @%zu -> @%zu +%zuB",
                         movement.origin.id, movement.origin.start,
                         movement.destination.start, movement.origin.size);
    }
    return count < 0 || (size_t)count >= sizeof(buffer) ? -1 :
           visual_line(output, buffer, columns);
}

static int visual_event_summary(FILE *output, const session_execution_result *result,
                                const session *current, size_t columns)
{
    if (result == NULL) return visual_line(output, "Nenhuma alteração neste passo.", columns);
    char *buffer = NULL;
    size_t length = 0;
    FILE *stream = open_memstream(&buffer, &length);
    if (stream == NULL) return -1;
    int printed = text_print_execution(stream, result, current, 0);
    int closed = fclose(stream);
    if (printed != 0 || closed != 0) {
        free(buffer);
        return -1;
    }
    int status = visual_line(output, buffer, columns);
    free(buffer);
    return status;
}

int visual_render(FILE *output, const player *current, size_t columns,
                  size_t rows, size_t list_offset, size_t event_offset)
{
    if (output == NULL || current == NULL) return -1;
    char line[256];
    if (columns < 40 || rows < 16) {
        if (visual_line(output, "Terminal pequeno", columns) != 0) return -1;
        int count = snprintf(line, sizeof(line), "Atual: %zux%zu", columns, rows);
        return count < 0 || (size_t)count >= sizeof(line) ||
               visual_line(output, line, columns) != 0 ||
               visual_line(output, "Mínimo: 40x16", columns) != 0 ? -1 : 0;
    }
    int count = current->script.count == 0
        ? snprintf(line, sizeof(line), "Nenhum passo no roteiro")
        : snprintf(line, sizeof(line), "Passo %zu de %zu", current->step_index,
                   current->script.count);
    if (count < 0 || (size_t)count >= sizeof(line) ||
        visual_line(output, line, columns) != 0) return -1;
    const command *step = player_current_command(current);
    count = step == NULL ? snprintf(line, sizeof(line), "Comando: antes do primeiro passo")
                         : snprintf(line, sizeof(line), "Comando (linha %zu): %s",
                                    step->line_number, step->source);
    if (count < 0 || visual_line(output, line, columns) != 0) return -1;
    const session_execution_result *result = player_current_result(current);
    if (!model_is_initialized(&current->current.state)) {
        if (visual_line(output, "Memória ainda não inicializada.", columns) != 0) return -1;
        return visual_event_summary(output, result, &current->current, columns);
    }
    if (visual_map(output, &current->current.state, columns) != 0) return -1;
    query_statistics stats = {0};
    if (session_query_stats(&current->current, &stats) != MODEL_OK) return -1;
    int compact = rows < 20;
    if (compact) {
        count = snprintf(line, sizeof(line), "Ocupado: %zu bytes | Livre: %zu bytes",
                         stats.occupied, stats.free);
        if (count < 0 || (size_t)count >= sizeof(line) ||
            visual_line(output, line, columns) != 0) return -1;
        count = columns >= 70
            ? snprintf(line, sizeof(line), "Buracos: %zu | Maior buraco livre: %zu bytes | Uso efetivo: %.2f%%",
                       stats.hole_count, stats.largest_hole, stats.usage_percent)
            : snprintf(line, sizeof(line), "Buracos: %zu | Maior buraco livre: %zu bytes",
                       stats.hole_count, stats.largest_hole);
        if (count < 0 || (size_t)count >= sizeof(line) ||
            visual_line(output, line, columns) != 0) return -1;
        if (columns < 70) {
            count = snprintf(line, sizeof(line), "Uso efetivo: %.2f%%", stats.usage_percent);
            if (count < 0 || (size_t)count >= sizeof(line) ||
                visual_line(output, line, columns) != 0) return -1;
        }
    } else if (text_print_stats(output, &stats) != 0) return -1;

    /* Reserva linhas para aviso e controles; lista e eventos compartilham o restante. */
    size_t reserved = columns >= 70 ? 4 : 3;
    size_t base = compact ? (columns >= 70 ? 10 : 11) : 14;
    size_t available = rows - reserved - base;
    size_t list_visible = available > 1 ? (available > 3 ? 2 : 1) : available;
    size_t blocks = current->current.state.block_count;
    if (list_offset >= blocks) list_offset = blocks - 1;
    size_t list_end = list_offset + list_visible;
    if (list_end > blocks) list_end = blocks;
    count = snprintf(line, sizeof(line), "Blocos j/k: %zu-%zu de %zu",
                     list_offset + 1, list_end, blocks);
    if (count < 0 || (size_t)count >= sizeof(line) ||
        visual_line(output, line, columns) != 0) return -1;
    for (size_t i = list_offset; i < list_end; ++i) {
        model_block block = current->current.state.blocks[i];
        if (block.id == 0) {
            count = snprintf(line, sizeof(line), "  livre @%zu +%zuB", block.start, block.size);
        } else {
            count = snprintf(line, sizeof(line), "  id=%" PRIu64 " @%zu +%zuB",
                             block.id, block.start, block.size);
        }
        if (count < 0 || (size_t)count >= sizeof(line) ||
            visual_line_color(output, line, columns, block.id) != 0) return -1;
    }
    if (visual_event_summary(output, result, &current->current, columns) != 0) return -1;
    size_t events = visual_event_count(result);
    if (event_offset >= events) event_offset = events == 0 ? 0 : events - 1;
    size_t event_visible = available - list_visible;
    size_t event_end = event_offset + event_visible;
    if (event_end > events) event_end = events;
    for (size_t i = event_offset; i < event_end; ++i) {
        count = snprintf(line, sizeof(line), "Evento %zu/%zu (u/d):", i + 1, events);
        if (count < 0 || (size_t)count >= sizeof(line)) return -1;
        if (fputs(line, output) == EOF || fputc(' ', output) == EOF ||
            visual_event_detail(output, result, i, columns - strlen(line) - 1) != 0) return -1;
    }
    return 0;
}

int visual_parse_interval(const char *text, double *seconds)
{
    if (text == NULL || seconds == NULL) return -1;
    while (isspace((unsigned char)*text)) ++text;
    long double value = 0;
    long double divisor = 1;
    int digits = 0;
    int separator = 0;
    for (; *text != '\0' && !isspace((unsigned char)*text); ++text) {
        if (isdigit((unsigned char)*text)) {
            unsigned int digit = (unsigned int)(*text - '0');
            if (separator) {
                divisor *= 10;
                value += digit / divisor;
            } else {
                value = value * 10 + digit;
            }
            ++digits;
            if (value > DBL_MAX) return -1;
        } else if ((*text == '.' || *text == ',') && !separator && digits != 0) {
            separator = 1;
        } else {
            return -1;
        }
    }
    while (isspace((unsigned char)*text)) ++text;
    if (*text != '\0' || digits == 0 || value <= 0 || !isfinite((double)value)) return -1;
    *seconds = (double)value;
    return 0;
}

static int visual_size(size_t *columns, size_t *rows)
{
    struct winsize window = {0};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) != 0) return -1;
    *columns = window.ws_col != 0 ? window.ws_col : 80;
    *rows = window.ws_row != 0 ? window.ws_row : 24;
    return 0;
}

static int visual_now(long double *seconds)
{
    struct timespec time = {0};
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) return -1;
    *seconds = (long double)time.tv_sec + (long double)time.tv_nsec / 1000000000.0L;
    return 0;
}

static int visual_load_file(player *current, const char *path, char *notice, size_t capacity)
{
    FILE *input = fopen(path, "rb");
    if (input == NULL) {
        snprintf(notice, capacity, "Erro: não foi possível ler o roteiro: %s", strerror(errno));
        return -1;
    }
    player candidate;
    player_init(&candidate, current->current.mode);
    command_parse_result parsed = player_load_script(&candidate, input);
    int read_errno = errno;
    int closed = fclose(input);
    if (parsed.status != COMMAND_PARSE_OK || closed == EOF) {
        if (parsed.status == COMMAND_PARSE_IO) {
            snprintf(notice, capacity, "Erro: não foi possível ler o roteiro: %s",
                     strerror(read_errno != 0 ? read_errno : EIO));
        } else if (parsed.status != COMMAND_PARSE_OK) {
            snprintf(notice, capacity, "Linha %zu: erro de sintaxe ou codificação no roteiro",
                     parsed.line_number);
        } else {
            snprintf(notice, capacity, "Erro: não foi possível fechar o roteiro");
        }
        player_dispose(&candidate);
        return -1;
    }
    session_status discarded = player_dispose(current);
    if (discarded.model_status != MODEL_OK || discarded.page.status != PAGE_OK) {
        player_dispose(&candidate);
        snprintf(notice, capacity, "Erro: não foi possível substituir o roteiro atual");
        return -1;
    }
    *current = candidate;
    snprintf(notice, capacity, "Roteiro carregado: %zu passos", current->script.count);
    return 0;
}

static void visual_navigation_notice(player_navigation_result result,
                                     char *notice, size_t capacity)
{
    if (result.status == PLAYER_BOUNDARY) {
        snprintf(notice, capacity, "Limite do roteiro alcançado");
    } else if (result.status == PLAYER_ERROR) {
        snprintf(notice, capacity, "Erro ao restaurar ou executar o passo (código %d)",
                 (int)result.model);
    } else {
        notice[0] = '\0';
    }
}

static int visual_footer(FILE *output, size_t columns, size_t rows,
                         const char *notice, int playing)
{
    if (columns < 40 || rows < 16) {
        return visual_line(output, "q sair; amplie o terminal", columns) != 0 ||
               fputs("> ", output) == EOF ? -1 : 0;
    }
    char status[320];
    int count = snprintf(status, sizeof(status), "%s%s", notice,
                         playing ? " Reproduzindo" : "");
    if (count < 0 || (size_t)count >= sizeof(status) ||
        visual_line(output, status, columns) != 0) return -1;
    if (columns >= 70) {
        if (visual_line(output, "Controles: n avançar | b voltar | r reiniciar | p TEMPO reproduzir",
                        columns) != 0 ||
            visual_line(output, "s pausar | o ARQUIVO abrir | j/k blocos | u/d eventos | q sair",
                        columns) != 0) return -1;
    } else if (visual_line(output, "Controles: n/b/r/p/s/o/j/k/u/d/q", columns) != 0) {
        return -1;
    }
    return fputs("> ", output) == EOF ? -1 : 0;
}

int visual_run(const char *initial_path, page_mode mode)
{
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        fputs("Erro: visual requer terminal interativo\n", stderr);
        return 1;
    }
    if (mode != PAGE_MODE_NORMAL && mode != PAGE_MODE_HUGE) return 1;
    player current;
    player_init(&current, mode);
    char notice[256] = {0};
    if (initial_path != NULL) visual_load_file(&current, initial_path, notice, sizeof(notice));
    struct sigaction action = {.sa_handler = visual_resize_signal};
    sigemptyset(&action.sa_mask);
    struct sigaction old_action = {0};
    if (sigaction(SIGWINCH, &action, &old_action) != 0) {
        player_dispose(&current);
        return 1;
    }
    char *line = NULL;
    size_t line_capacity = 0;
    size_t list_offset = 0;
    size_t event_offset = 0;
    double interval = 0;
    long double deadline = 0;
    int playing = 0;
    int status = 0;
    for (;;) {
        visual_resized = 0;
        size_t columns = 0, rows = 0;
        if (visual_size(&columns, &rows) != 0 ||
            fputs("\033[2J\033[H", stdout) == EOF ||
            visual_render(stdout, &current, columns, rows, list_offset, event_offset) != 0 ||
            visual_footer(stdout, columns, rows, notice, playing) != 0 ||
            fflush(stdout) == EOF) {
            status = 1;
            break;
        }
        notice[0] = '\0';
        int timeout = -1;
        if (playing) {
            long double now = 0;
            if (visual_now(&now) != 0) { status = 1; break; }
            long double remaining = (deadline - now) * 1000.0L;
            if (remaining <= 0) {
                timeout = 0;
            } else if (remaining >= INT_MAX) {
                timeout = INT_MAX;
            } else {
                timeout = (int)remaining;
                if ((long double)timeout < remaining) ++timeout;
            }
        }
        if (visual_resized) continue;
        struct pollfd input = {.fd = STDIN_FILENO, .events = POLLIN};
        int ready = poll(&input, 1, timeout);
        if (ready < 0) {
            if (errno == EINTR) continue;
            status = 1;
            break;
        }
        if (visual_resized) continue;
        if (ready == 0) {
            player_navigation_result result = player_advance(&current);
            visual_navigation_notice(result, notice, sizeof(notice));
            event_offset = 0;
            list_offset = 0;
            if (result.status != PLAYER_OK || current.step_index == current.script.count) {
                playing = 0;
            } else {
                long double now = 0;
                if (visual_now(&now) != 0) { status = 1; break; }
                deadline = now + interval;
            }
            continue;
        }
        if (getline(&line, &line_capacity, stdin) < 0) {
            if (ferror(stdin)) status = 1;
            break;
        }
        char *cursor = line;
        while (isspace((unsigned char)*cursor)) ++cursor;
        size_t length = strlen(cursor);
        while (length != 0 && isspace((unsigned char)cursor[length - 1])) cursor[--length] = '\0';
        if (strcmp(cursor, "q") == 0) { playing = 0; break; }
        if (strcmp(cursor, "n") == 0 || strcmp(cursor, "b") == 0 ||
            strcmp(cursor, "r") == 0) {
            playing = 0;
            player_navigation_result result = *cursor == 'n' ? player_advance(&current) :
                                              *cursor == 'b' ? player_back(&current) :
                                                               player_restart(&current);
            visual_navigation_notice(result, notice, sizeof(notice));
            list_offset = 0;
            event_offset = 0;
        } else if (strcmp(cursor, "s") == 0) {
            playing = 0;
            snprintf(notice, sizeof(notice), "Reprodução pausada");
        } else if (cursor[0] == 'p' && (cursor[1] == '\0' || isspace((unsigned char)cursor[1]))) {
            playing = 0;
            const char *value = cursor + 1;
            if (visual_parse_interval(value, &interval) != 0) {
                snprintf(notice, sizeof(notice), "Erro: intervalo deve ser decimal positivo");
            } else if (current.step_index >= current.script.count) {
                snprintf(notice, sizeof(notice), "Fim do roteiro");
            } else {
                long double now = 0;
                if (visual_now(&now) != 0) { status = 1; break; }
                playing = 1;
                deadline = now + interval;
            }
        } else if (cursor[0] == 'o' && (cursor[1] == '\0' || isspace((unsigned char)cursor[1]))) {
            playing = 0;
            char *path = cursor + 1;
            while (isspace((unsigned char)*path)) ++path;
            if (*path == '\0') {
                snprintf(notice, sizeof(notice), "Seleção de roteiro cancelada");
            } else if (visual_load_file(&current, path, notice, sizeof(notice)) == 0) {
                list_offset = 0;
                event_offset = 0;
            }
        } else if (strcmp(cursor, "j") == 0) {
            if (model_is_initialized(&current.current.state) &&
                list_offset + 1 < current.current.state.block_count) ++list_offset;
        } else if (strcmp(cursor, "k") == 0) {
            if (list_offset != 0) --list_offset;
        } else if (strcmp(cursor, "d") == 0) {
            size_t events = visual_event_count(player_current_result(&current));
            if (event_offset < events && events - event_offset > 1) ++event_offset;
        } else if (strcmp(cursor, "u") == 0) {
            if (event_offset != 0) --event_offset;
        } else {
            snprintf(notice, sizeof(notice), "Comando de controle desconhecido");
        }
    }
    free(line);
    sigaction(SIGWINCH, &old_action, NULL);
    session_status disposed = player_dispose(&current);
    if (disposed.model_status != MODEL_OK || disposed.page.status != PAGE_OK) status = 1;
    return status;
}
