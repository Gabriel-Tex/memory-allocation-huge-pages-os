#include "visual.h"

#include "text.h"

#include <inttypes.h>

static size_t visual_address(size_t column, size_t width, size_t total)
{
    return (total / width) * column + ((total % width) * column) / width;
}

static size_t visual_position(size_t address, size_t total, size_t width)
{
    long double scaled = (long double)address * (long double)width / (long double)total;
    return scaled >= (long double)width ? width - 1 : (size_t)scaled;
}

static int visual_map(FILE *output, const model_state *state, size_t columns)
{
    size_t width = columns > 82 ? 80 : columns - 2;
    if (fprintf(output, "Escala: @0") < 0) return -1;
    if (fprintf(output, " .. @%zu\n", state->total_size - 1) < 0) return -1;
    if (fputc('[', output) == EOF) return -1;
    size_t block_index = 0;
    for (size_t column = 0; column < width; ++column) {
        size_t address = visual_address(column, width, state->total_size);
        while (block_index + 1 < state->block_count &&
               address >= state->blocks[block_index].start + state->blocks[block_index].size) {
            ++block_index;
        }
        uint64_t id = state->blocks[block_index].id;
        if (id != 0 && fprintf(output, "\033[38;5;%um#\033[0m",
                               (unsigned)(33u + id % 180u)) < 0) return -1;
        if (id == 0 && fputc('.', output) == EOF) return -1;
    }
    if (fputs("]\n ", output) == EOF) return -1;
    size_t pointer = visual_position(state->next_fit_cursor, state->total_size, width);
    for (size_t i = 0; i < width; ++i) {
        if (fputc(i == pointer ? '^' : ' ', output) == EOF) return -1;
    }
    return fprintf(output, "  ponteiro Next Fit @%zu\n", state->next_fit_cursor) < 0 ? -1 : 0;
}

static int visual_event(FILE *output, const session_execution_result *result,
                        const session *current)
{
    if (result == NULL) {
        return fputs("Nenhuma alteração neste passo.\n", output) == EOF ? -1 : 0;
    }
    if (text_print_execution(output, result, current, 0) != 0) return -1;
    if (result->kind == COMMAND_ALLOC) {
        if (result->status == MODEL_OK &&
            fprintf(output, "Buraco escolhido: @%zu +%zuB\n",
                    result->allocation.chosen_hole.start,
                    result->allocation.chosen_hole.size) < 0) return -1;
        if (fputs("Buracos examinados:", output) == EOF) return -1;
        for (size_t i = 0; i < result->allocation.examined_count; ++i) {
            model_block hole = result->allocation.examined_holes[i];
            if (fprintf(output, " @%zu +%zuB", hole.start, hole.size) < 0) return -1;
        }
        return fputc('\n', output) == EOF ? -1 : 0;
    }
    if (result->kind == COMMAND_FREE_ID || result->kind == COMMAND_FREE_ADDR) {
        if (result->status == MODEL_OK) {
            for (size_t i = 0; i < result->release.merged_count; ++i) {
                model_block hole = result->release.merged_holes[i];
                if (fprintf(output, "Buraco unido: @%zu +%zuB\n", hole.start, hole.size) < 0)
                    return -1;
            }
            if (fprintf(output, "Buraco final: @%zu +%zuB\n",
                        result->release.final_hole.start, result->release.final_hole.size) < 0)
                return -1;
        }
    }
    if (result->kind == COMMAND_DEFRAG && result->status == MODEL_OK) {
        for (size_t i = 0; i < result->compaction.moved_count; ++i) {
            compaction_movement movement = result->compaction.movements[i];
            if (fprintf(output, "Movido id=%" PRIu64 ": @%zu -> @%zu +%zuB\n",
                        movement.origin.id, movement.origin.start,
                        movement.destination.start, movement.origin.size) < 0) return -1;
        }
    }
    return 0;
}

int visual_render(FILE *output, const player *current, size_t columns,
                  size_t rows, size_t list_offset)
{
    if (output == NULL || current == NULL) return -1;
    if (columns < 40 || rows < 16) {
        return fprintf(output, "Terminal pequeno: mínimo de 40 colunas e 16 linhas (atual: %zux%zu).\n",
                       columns, rows) < 0 ? -1 : 0;
    }
    if (current->script.count == 0) {
        if (fputs("Nenhum passo no roteiro\n", output) == EOF) return -1;
    } else if (fprintf(output, "Passo %zu de %zu\n", current->step_index,
                       current->script.count) < 0) return -1;
    const command *step = player_current_command(current);
    if (step == NULL) {
        if (fputs("Comando: antes do primeiro passo\n", output) == EOF) return -1;
    } else if (fprintf(output, "Comando (linha %zu): %s\n", step->line_number,
                       step->source) < 0) return -1;
    if (!model_is_initialized(&current->current.state)) {
        if (fputs("Memória ainda não inicializada.\n", output) == EOF) return -1;
    } else {
        if (visual_map(output, &current->current.state, columns) != 0) return -1;
        query_statistics stats = {0};
        if (session_query_stats(&current->current, &stats) != MODEL_OK ||
            text_print_stats(output, &stats) != 0) return -1;
        if (fputs("Blocos (j/k para percorrer):\n", output) == EOF) return -1;
        size_t visible = rows > 22 ? rows - 22 : 1;
        size_t end = current->current.state.block_count;
        if (list_offset > end) list_offset = end;
        for (size_t i = list_offset; i < end && i - list_offset < visible; ++i) {
            model_block block = current->current.state.blocks[i];
            if (block.id == 0) {
                if (fprintf(output, "  livre @%zu +%zuB\n", block.start, block.size) < 0)
                    return -1;
            } else if (fprintf(output, "  \033[38;5;%umid=%" PRIu64 "\033[0m @%zu +%zuB\n",
                               (unsigned)(33u + block.id % 180u), block.id,
                               block.start, block.size) < 0) return -1;
        }
        if (end - list_offset > visible && fputs("  ↓ mais blocos\n", output) == EOF)
            return -1;
    }
    return visual_event(output, player_current_result(current), &current->current);
}
