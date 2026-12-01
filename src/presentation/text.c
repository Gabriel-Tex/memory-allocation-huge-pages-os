#include "text.h"

#include <inttypes.h>
#include <stdio.h>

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
    case MODEL_RESOURCE_ERROR:
        return snprintf(buffer, capacity, "Erro: não foi possível preparar a alocação");
    case MODEL_INVALID_STATE:
        return snprintf(buffer, capacity, "Erro: estado lógico inválido");
    }
    return -1;
}
