#include "text.h"

#include <inttypes.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define TEXT_MAP_COLUMNS 64u

int text_allocation_message(const allocation_result *result, char *buffer, size_t capacity)
{
    if (result == NULL || buffer == NULL || capacity == 0) {
        return -1;
    }
    switch (result->status) {
    case MODEL_OK:
        return snprintf(buffer, capacity, "Bloco id=%" PRIu64 " alocado em @%zu +%zuB",
                        result->affected_block.id, result->affected_block.start,
                        result->affected_block.size);
    case MODEL_NO_SPACE:
        return snprintf(buffer, capacity,
                        "Erro: sem espaço contíguo para %zu bytes (livre total: %zu, maior buraco: %zu)",
                        result->requested_size, result->free_total, result->largest_hole);
    case MODEL_NOT_INITIALIZED:
        return snprintf(buffer, capacity, "Erro: inicialize a memória com init antes de alocar");
    case MODEL_INVALID_SIZE:
        return snprintf(buffer, capacity, "Erro: o tamanho da alocação deve ser um inteiro positivo");
    case MODEL_ID_EXHAUSTED:
        return snprintf(buffer, capacity, "Erro: não há IDs disponíveis para alocação");
    case MODEL_INVALID_ID:
    case MODEL_INVALID_ADDRESS:
    case MODEL_ID_NOT_FOUND:
    case MODEL_ADDRESS_NOT_FOUND:
        return -1;
    case MODEL_RESOURCE_ERROR:
        return snprintf(buffer, capacity, "Erro: não foi possível preparar a alocação");
    case MODEL_INVALID_STATE:
        return snprintf(buffer, capacity, "Erro: estado lógico inválido");
    case MODEL_INVALID_OPTION:
        return -1;
    }
    return -1;
}

int text_release_message(const release_result *result, char *buffer, size_t capacity)
{
    if (result == NULL || buffer == NULL || capacity == 0) {
        return -1;
    }
    switch (result->status) {
    case MODEL_OK:
        return snprintf(buffer, capacity, "Bloco id=%" PRIu64 " liberado em @%zu +%zuB",
                        result->affected_block.id, result->affected_block.start,
                        result->affected_block.size);
    case MODEL_NOT_INITIALIZED:
        return snprintf(buffer, capacity, "Erro: inicialize a memória com init antes de liberar");
    case MODEL_INVALID_ID:
        return snprintf(buffer, capacity, "Erro: o ID deve ser um inteiro positivo");
    case MODEL_INVALID_ADDRESS:
        return snprintf(buffer, capacity, "Erro: o endereço deve ser um inteiro não negativo");
    case MODEL_ID_NOT_FOUND:
        return snprintf(buffer, capacity, "Erro: ID %" PRIu64 " não está alocado", result->requested_id);
    case MODEL_ADDRESS_NOT_FOUND:
        return snprintf(buffer, capacity, "Erro: endereço @%zu não inicia um bloco alocado",
                        result->requested_address);
    case MODEL_RESOURCE_ERROR:
        return snprintf(buffer, capacity, "Erro: não foi possível preparar a liberação");
    case MODEL_INVALID_STATE:
        return snprintf(buffer, capacity, "Erro: estado lógico inválido");
    case MODEL_INVALID_OPTION:
        return -1;
    case MODEL_INVALID_SIZE:
    case MODEL_NO_SPACE:
    case MODEL_ID_EXHAUSTED:
        return -1;
    }
    return -1;
}

int text_page_message(page_result result, page_mode mode, char *buffer, size_t capacity)
{
    if (buffer == NULL || capacity == 0) {
        return -1;
    }
    if (result.status == PAGE_OK) {
        return snprintf(buffer, capacity, "Região de dados preparada");
    }
    if (result.status == PAGE_MAPPING_ERROR && mode == PAGE_MODE_HUGE) {
        if (result.system_errno == ENOMEM) {
            return snprintf(buffer, capacity,
                            "Erro: HugeTLB de 2 MiB indisponível (sem páginas reservadas suficientes)");
        }
        if (result.system_errno == EPERM || result.system_errno == EACCES) {
            return snprintf(buffer, capacity, "Erro: sem permissão para HugeTLB de 2 MiB");
        }
        if (result.system_errno == EINVAL || result.system_errno == ENOSYS) {
            return snprintf(buffer, capacity, "Erro: HugeTLB de 2 MiB não suportado");
        }
    }
    switch (result.status) {
    case PAGE_INVALID_ARGUMENT:
        return snprintf(buffer, capacity, "Erro: argumento inválido para a região de dados");
    case PAGE_OVERFLOW:
        return snprintf(buffer, capacity, "Erro: tamanho mapeado excede o limite representável");
    case PAGE_MAPPING_ERROR:
        return snprintf(buffer, capacity, "Erro: falha em mmap: %s", strerror(result.system_errno));
    case PAGE_ADVICE_ERROR:
        return snprintf(buffer, capacity, "Erro: falha em madvise: %s", strerror(result.system_errno));
    case PAGE_UNMAP_ERROR:
        return snprintf(buffer, capacity, "Erro: falha em munmap: %s", strerror(result.system_errno));
    case PAGE_OUT_OF_RANGE:
        return snprintf(buffer, capacity, "Erro: acesso fora da memória lógica");
    case PAGE_OK:
        break;
    }
    return -1;
}

int text_print_stats(FILE *output, const query_statistics *statistics)
{
    if (output == NULL || statistics == NULL) {
        return -1;
    }
    return fprintf(output,
                   "== Estatísticas ==\n"
                   "Tamanho total: %zu bytes\n"
                   "Ocupado: %zu bytes | Livre: %zu bytes\n"
                   "Buracos (fragmentação externa): %zu\n"
                   "Maior buraco livre: %zu bytes\n"
                   "Uso efetivo: %.2f%%\n",
                   statistics->total_size, statistics->occupied, statistics->free,
                   statistics->hole_count, statistics->largest_hole,
                   statistics->usage_percent) < 0 ? -1 : 0;
}

static size_t text_id_width(const query_view *view)
{
    size_t width = 1;
    for (size_t i = 0; i < view->block_count; ++i) {
        if (view->blocks[i].id == 0) {
            continue;
        }
        size_t digits = 1;
        for (uint64_t id = view->blocks[i].id; id >= 10; id /= 10) {
            ++digits;
        }
        if (digits > width) {
            width = digits;
        }
    }
    return width;
}

static int text_repeat(FILE *output, char symbol, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (fputc(symbol, output) == EOF) {
            return -1;
        }
    }
    return 0;
}

static int text_map_row(FILE *output, const query_view *view, size_t start,
                        size_t end, size_t width, int identifiers)
{
    if (fputc('[', output) == EOF) {
        return -1;
    }
    size_t block_index = 0;
    while (block_index + 1 < view->block_count &&
           view->blocks[block_index].start + view->blocks[block_index].size <= start) {
        ++block_index;
    }
    for (size_t address = start; address < end; ++address) {
        while (block_index + 1 < view->block_count &&
               address == view->blocks[block_index].start + view->blocks[block_index].size) {
            ++block_index;
        }
        uint64_t id = view->blocks[block_index].id;
        if (identifiers && id != 0) {
            if (fprintf(output, "%*" PRIu64, (int)width, id) < 0) {
                return -1;
            }
        } else {
            if (text_repeat(output, id == 0 ? '.' : '#', width) != 0) {
                return -1;
            }
        }
    }
    return fputs("]\n", output) == EOF ? -1 : 0;
}

int text_print_map(FILE *output, const query_view *view,
                   const query_statistics *statistics)
{
    if (output == NULL || view == NULL || statistics == NULL || view->blocks == NULL ||
        view->block_count == 0 || view->total_size != statistics->total_size) {
        return -1;
    }
    size_t width = text_id_width(view);
    size_t chunk_size = TEXT_MAP_COLUMNS / width;
    if (chunk_size == 0) {
        chunk_size = 1;
    }
    if (fprintf(output, "Mapa de Memória (%zu bytes)\n", view->total_size) < 0) {
        return -1;
    }
    for (size_t start = 0; start < view->total_size;) {
        size_t count = view->total_size - start;
        if (count > chunk_size) {
            count = chunk_size;
        }
        size_t end = start + count;
        if (view->total_size > chunk_size &&
            fprintf(output, "Endereços %zu-%zu:\n", start, end - 1) < 0) {
            return -1;
        }
        if (text_repeat(output, '-', count * width + 2) != 0 || fputc('\n', output) == EOF ||
            text_map_row(output, view, start, end, width, 0) != 0 ||
            text_map_row(output, view, start, end, width, 1) != 0 ||
            text_repeat(output, '-', count * width + 2) != 0 || fputc('\n', output) == EOF) {
            return -1;
        }
        start = end;
    }
    if (fputs("Blocos ativos: ", output) == EOF) {
        return -1;
    }
    size_t active = 0;
    for (size_t i = 0; i < view->block_count; ++i) {
        model_block block = view->blocks[i];
        if (block.id == 0) {
            continue;
        }
        if (active != 0 && fputs(" | ", output) == EOF) {
            return -1;
        }
        if (fprintf(output, "[id=%" PRIu64 "] @%zu +%zuB (usado=%zuB)",
                    block.id, block.start, block.size, block.size) < 0) {
            return -1;
        }
        ++active;
    }
    if (active == 0 && fputs("nenhum", output) == EOF) {
        return -1;
    }
    return fputc('\n', output) == EOF ? -1 : text_print_stats(output, statistics);
}

static int text_print_model_error(FILE *output, model_status status)
{
    switch (status) {
    case MODEL_NOT_INITIALIZED:
        return fputs("Erro: inicialize a memória com init antes de consultar ou compactar\n",
                     output) == EOF ? -1 : 0;
    case MODEL_INVALID_SIZE:
        return fputs("Erro: o tamanho da memória deve ser um inteiro positivo\n", output) == EOF ? -1 : 0;
    case MODEL_RESOURCE_ERROR:
        return fputs("Erro: não foi possível preparar a operação\n", output) == EOF ? -1 : 0;
    case MODEL_INVALID_STATE:
        return fputs("Erro: estado lógico inválido\n", output) == EOF ? -1 : 0;
    case MODEL_INVALID_OPTION:
        return fputs("Erro: opção inválida\n", output) == EOF ? -1 : 0;
    default:
        return fputs("Erro: operação inválida\n", output) == EOF ? -1 : 0;
    }
}

int text_print_execution(FILE *output, const session_execution_result *result,
                         const session *current, int line_on_error)
{
    if (output == NULL || result == NULL || current == NULL) {
        return -1;
    }
    if (result->status != MODEL_OK && line_on_error && result->line_number != 0 &&
        fprintf(output, "Linha %zu: ", result->line_number) < 0) {
        return -1;
    }
    if (result->page.status != PAGE_OK) {
        char message[256];
        int count = text_page_message(result->page, current->mode, message, sizeof(message));
        return count < 0 || (size_t)count >= sizeof(message) ||
               fprintf(output, "%s\n", message) < 0 ? -1 : 0;
    }
    if (result->kind == COMMAND_ALLOC) {
        char message[256];
        int count = text_allocation_message(&result->allocation, message, sizeof(message));
        return count < 0 || (size_t)count >= sizeof(message) ||
               fprintf(output, "%s\n", message) < 0 ? -1 : 0;
    }
    if (result->kind == COMMAND_FREE_ID || result->kind == COMMAND_FREE_ADDR) {
        char message[256];
        int count = text_release_message(&result->release, message, sizeof(message));
        return count < 0 || (size_t)count >= sizeof(message) ||
               fprintf(output, "%s\n", message) < 0 ? -1 : 0;
    }
    if (result->status != MODEL_OK) {
        return text_print_model_error(output, result->status);
    }
    switch (result->kind) {
    case COMMAND_INIT:
        return fprintf(output, "Memória inicializada: %zu bytes\n",
                       current->state.total_size) < 0 ? -1 : 0;
    case COMMAND_DEFRAG: {
        const char *option = result->option == SESSION_COMPACT_INIT ? "init" :
                             result->option == SESSION_COMPACT_END ? "end" : "opt";
        return fprintf(output, "Compactação %s: %zu blocos movidos, %zu bytes deslocados\n",
                       option,
                       result->compaction.moved_count, result->compaction.moved_bytes) < 0 ? -1 : 0;
    }
    case COMMAND_SHOW:
        return text_print_map(output, &result->view, &result->statistics);
    case COMMAND_STATS:
        return text_print_stats(output, &result->statistics);
    default:
        return -1;
    }
}

int text_print_parse_error(FILE *output, command_parse_result result)
{
    if (output == NULL) {
        return -1;
    }
    if (result.line_number != 0 && fprintf(output, "Linha %zu: ", result.line_number) < 0) {
        return -1;
    }
    switch (result.status) {
    case COMMAND_PARSE_UNKNOWN:
        return fputs("Erro: comando desconhecido\n", output) == EOF ? -1 : 0;
    case COMMAND_PARSE_ARITY:
        return fprintf(output, "Erro: quantidade de argumentos inválida (esperado: %zu, recebido: %zu)\n",
                       result.expected, result.received) < 0 ? -1 : 0;
    case COMMAND_PARSE_INTEGER:
        return fputs("Erro: argumento deve ser um inteiro decimal\n", output) == EOF ? -1 : 0;
    case COMMAND_PARSE_RANGE:
        return fputs("Erro: inteiro fora da faixa representável\n", output) == EOF ? -1 : 0;
    case COMMAND_PARSE_ALGORITHM:
        return fputs("Erro: algoritmo desconhecido\n", output) == EOF ? -1 : 0;
    case COMMAND_PARSE_OPTION:
        return fputs("Erro: opção de defrag desconhecida\n", output) == EOF ? -1 : 0;
    case COMMAND_PARSE_RESOURCE:
        return fputs("Erro: não foi possível preparar os comandos\n", output) == EOF ? -1 : 0;
    case COMMAND_PARSE_ENCODING:
        return fputs("Erro: codificação UTF-8 inválida no roteiro\n", output) == EOF ? -1 : 0;
    case COMMAND_PARSE_IO:
        return fputs("Erro: não foi possível ler os comandos\n", output) == EOF ? -1 : 0;
    case COMMAND_PARSE_OK:
    case COMMAND_PARSE_SKIP:
        return -1;
    }
    return -1;
}
