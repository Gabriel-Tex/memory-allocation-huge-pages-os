#include "text.h"

#include <inttypes.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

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
