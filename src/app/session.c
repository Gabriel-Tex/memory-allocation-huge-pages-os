#include "session.h"

#include <stddef.h>

#define PATTERN_CHUNK_SIZE 4096u

static session_status session_answer(model_status status, page_result page)
{
    return (session_status){.model_status = status, .page = page};
}

static page_result session_page_ok(void)
{
    return (page_result){.status = PAGE_OK};
}

static int session_valid(const session *current)
{
    if (current == NULL || !model_validate(&current->state) ||
        (current->mode != PAGE_MODE_NORMAL && current->mode != PAGE_MODE_HUGE)) {
        return 0;
    }
    if (!model_is_initialized(&current->state)) {
        return current->region.data == NULL;
    }
    return current->region.data != NULL &&
           current->region.logical_size == current->state.total_size &&
           current->region.mode == current->mode;
}

unsigned char session_pattern_byte(uint64_t id, size_t offset)
{
    return (unsigned char)(id * UINT64_C(131) + (uint64_t)offset * UINT64_C(17));
}

static page_result session_discard_candidate(session *current, page_region *candidate)
{
    page_result discarded = page_region_destroy(candidate);
    if (discarded.status != PAGE_OK) {
        current->pending_region = *candidate;
    }
    return discarded;
}

session_status session_restore(session *current, const model_state *snapshot)
{
    if (!session_valid(current) || snapshot == NULL || !model_validate(snapshot)) {
        return session_answer(MODEL_INVALID_STATE, session_page_ok());
    }
    if (current->pending_region.data != NULL) {
        page_result pending = page_region_destroy(&current->pending_region);
        if (pending.status != PAGE_OK) {
            return session_answer(MODEL_RESOURCE_ERROR, pending);
        }
    }
    model_state candidate_state = {0};
    model_status copied = model_copy(&candidate_state, snapshot);
    if (copied != MODEL_OK) {
        return session_answer(copied, session_page_ok());
    }
    page_region candidate_region = {0};
    page_result page = session_page_ok();
    if (model_is_initialized(snapshot)) {
        page = page_region_create(&candidate_region, snapshot->total_size, current->mode);
        if (page.status != PAGE_OK) {
            page_result discarded = session_discard_candidate(current, &candidate_region);
            model_dispose(&candidate_state);
            return session_answer(MODEL_RESOURCE_ERROR,
                                  discarded.status == PAGE_OK ? page : discarded);
        }
        unsigned char bytes[PATTERN_CHUNK_SIZE];
        for (size_t i = 0; i < snapshot->block_count; ++i) {
            model_block block = snapshot->blocks[i];
            if (block.id == 0) continue;
            for (size_t written = 0; written < block.size;) {
                size_t count = block.size - written;
                if (count > sizeof(bytes)) count = sizeof(bytes);
                for (size_t j = 0; j < count; ++j) {
                    bytes[j] = session_pattern_byte(block.id, written + j);
                }
                page = page_region_write(&candidate_region, block.start + written, bytes, count);
                if (page.status != PAGE_OK) {
                    page_result discarded = session_discard_candidate(current, &candidate_region);
                    model_dispose(&candidate_state);
                    return session_answer(MODEL_RESOURCE_ERROR,
                                          discarded.status == PAGE_OK ? page : discarded);
                }
                written += count;
            }
        }
    }
    page = page_region_destroy(&current->region);
    if (page.status != PAGE_OK) {
        page_result discarded = session_discard_candidate(current, &candidate_region);
        model_dispose(&candidate_state);
        return session_answer(MODEL_RESOURCE_ERROR,
                              discarded.status == PAGE_OK ? page : discarded);
    }
    model_dispose(&current->state);
    current->state = candidate_state;
    current->region = candidate_region;
    return session_answer(MODEL_OK, session_page_ok());
}

session_status session_init_memory(session *current, int64_t size)
{
    if (!session_valid(current)) {
        return session_answer(MODEL_INVALID_STATE, session_page_ok());
    }
    if (current->pending_region.data != NULL) {
        page_result pending = page_region_destroy(&current->pending_region);
        if (pending.status != PAGE_OK) {
            return session_answer(MODEL_RESOURCE_ERROR, pending);
        }
    }
    model_state candidate_state = {0};
    model_status model = model_init(&candidate_state, size);
    if (model != MODEL_OK) {
        return session_answer(model, session_page_ok());
    }
    page_region candidate_region = {0};
    page_result page = page_region_create(&candidate_region, candidate_state.total_size,
                                          current->mode);
    if (page.status != PAGE_OK) {
        page_result discarded = session_discard_candidate(current, &candidate_region);
        model_dispose(&candidate_state);
        return session_answer(MODEL_RESOURCE_ERROR,
                              discarded.status == PAGE_OK ? page : discarded);
    }
    page = page_region_destroy(&current->region);
    if (page.status != PAGE_OK) {
        page_result discarded = session_discard_candidate(current, &candidate_region);
        model_dispose(&candidate_state);
        return session_answer(MODEL_RESOURCE_ERROR,
                              discarded.status == PAGE_OK ? page : discarded);
    }
    model_dispose(&current->state);
    current->state = candidate_state;
    current->region = candidate_region;
    return session_answer(MODEL_OK, session_page_ok());
}

static allocation_result session_select(model_state *state, int64_t size, session_fit fit)
{
    switch (fit) {
    case SESSION_FIRST:
        return allocation_first_fit(state, size);
    case SESSION_BEST:
        return allocation_best_fit(state, size);
    case SESSION_WORST:
        return allocation_worst_fit(state, size);
    case SESSION_NEXT:
        return allocation_next_fit(state, size);
    }
    return (allocation_result){.status = MODEL_INVALID_STATE};
}

session_allocation_result session_allocate(session *current, int64_t size, session_fit fit)
{
    session_allocation_result answer = {
        .allocation = {.status = MODEL_INVALID_STATE},
        .page = {.status = PAGE_OK},
    };
    if (!session_valid(current)) {
        return answer;
    }
    if (!model_is_initialized(&current->state)) {
        answer.allocation.status = MODEL_NOT_INITIALIZED;
        return answer;
    }
    model_state candidate = {0};
    answer.allocation.status = model_copy(&candidate, &current->state);
    if (answer.allocation.status != MODEL_OK) {
        return answer;
    }
    answer.allocation = session_select(&candidate, size, fit);
    if (answer.allocation.status != MODEL_OK) {
        model_dispose(&candidate);
        return answer;
    }
    model_block block = answer.allocation.affected_block;
    unsigned char bytes[PATTERN_CHUNK_SIZE];
    for (size_t written = 0; written < block.size;) {
        size_t count = block.size - written;
        if (count > sizeof(bytes)) {
            count = sizeof(bytes);
        }
        for (size_t i = 0; i < count; ++i) {
            bytes[i] = session_pattern_byte(block.id, written + i);
        }
        answer.page = page_region_write(&current->region, block.start + written, bytes, count);
        if (answer.page.status != PAGE_OK) {
            answer.allocation.status = MODEL_RESOURCE_ERROR;
            model_dispose(&candidate);
            return answer;
        }
        written += count;
    }
    /* A escrita atinge apenas um buraco antigo; o estado novo passa a valer ao fim. */
    model_dispose(&current->state);
    current->state = candidate;
    return answer;
}

release_result session_release_by_id(session *current, int64_t id)
{
    if (!session_valid(current)) {
        return (release_result){.status = MODEL_INVALID_STATE};
    }
    return release_by_id(&current->state, id);
}

release_result session_release_by_address(session *current, int64_t address)
{
    if (!session_valid(current)) {
        return (release_result){.status = MODEL_INVALID_STATE};
    }
    return release_by_address(&current->state, address);
}

session_compaction_result session_compact(session *current, session_compact_option option)
{
    session_compaction_result answer = {
        .compaction = {.status = MODEL_INVALID_STATE},
        .page = {.status = PAGE_OK},
    };
    if (!session_valid(current)) {
        return answer;
    }
    if (!model_is_initialized(&current->state)) {
        answer.compaction.status = MODEL_NOT_INITIALIZED;
        return answer;
    }
    if (option != SESSION_COMPACT_END && option != SESSION_COMPACT_INIT &&
        option != SESSION_COMPACT_OPT) {
        answer.compaction.status = MODEL_INVALID_OPTION;
        return answer;
    }
    model_state candidate = {0};
    answer.compaction.status = model_copy(&candidate, &current->state);
    if (answer.compaction.status != MODEL_OK) {
        return answer;
    }
    if (option == SESSION_COMPACT_END) {
        answer.compaction = compaction_end(&candidate);
    } else if (option == SESSION_COMPACT_INIT) {
        answer.compaction = compaction_init(&candidate);
    } else {
        answer.compaction = compaction_opt(&candidate);
    }
    if (answer.compaction.status != MODEL_OK) {
        model_dispose(&candidate);
        return answer;
    }
    for (size_t i = 0; i < answer.compaction.moved_count; ++i) {
        compaction_movement movement = answer.compaction.movements[i];
        if (movement.origin.id != movement.destination.id ||
            movement.origin.size != movement.destination.size ||
            page_region_check_range(&current->region, movement.origin.start,
                                    movement.origin.size).status != PAGE_OK ||
            page_region_check_range(&current->region, movement.destination.start,
                                    movement.destination.size).status != PAGE_OK) {
            answer.compaction.status = MODEL_INVALID_STATE;
            answer.page.status = PAGE_OUT_OF_RANGE;
            model_dispose(&candidate);
            return answer;
        }
    }
    /* Prefixo à esquerda em ordem direta; sufixo à direita em ordem inversa. */
    for (size_t i = 0; i < answer.compaction.moved_count; ++i) {
        compaction_movement movement = answer.compaction.movements[i];
        if (movement.destination.start < movement.origin.start) {
            answer.page = page_region_move(&current->region, movement.destination.start,
                                           movement.origin.start, movement.origin.size);
            if (answer.page.status != PAGE_OK) {
                answer.compaction.status = MODEL_RESOURCE_ERROR;
                model_dispose(&candidate);
                return answer;
            }
        }
    }
    for (size_t i = answer.compaction.moved_count; i > 0; --i) {
        compaction_movement movement = answer.compaction.movements[i - 1];
        if (movement.destination.start > movement.origin.start) {
            answer.page = page_region_move(&current->region, movement.destination.start,
                                           movement.origin.start, movement.origin.size);
            if (answer.page.status != PAGE_OK) {
                answer.compaction.status = MODEL_RESOURCE_ERROR;
                model_dispose(&candidate);
                return answer;
            }
        }
    }
    model_dispose(&current->state);
    current->state = candidate;
    return answer;
}

model_status session_query_show(const session *current, query_view *view)
{
    if (!session_valid(current)) {
        return MODEL_INVALID_STATE;
    }
    return query_show(&current->state, view);
}

model_status session_query_stats(const session *current, query_statistics *statistics)
{
    if (!session_valid(current)) {
        return MODEL_INVALID_STATE;
    }
    return query_stats(&current->state, statistics);
}

session_status session_read_active(const session *current, int64_t id,
                                   size_t offset, void *buffer, size_t size)
{
    if (!session_valid(current)) {
        return session_answer(MODEL_INVALID_STATE, session_page_ok());
    }
    if (!model_is_initialized(&current->state)) {
        return session_answer(MODEL_NOT_INITIALIZED, session_page_ok());
    }
    if (id <= 0) {
        return session_answer(MODEL_INVALID_ID, session_page_ok());
    }
    for (size_t i = 0; i < current->state.block_count; ++i) {
        model_block block = current->state.blocks[i];
        if (block.id == (uint64_t)id) {
            if (offset > block.size || size > block.size - offset) {
                return session_answer(MODEL_OK, (page_result){.status = PAGE_OUT_OF_RANGE});
            }
            return session_answer(MODEL_OK,
                                  page_region_read(&current->region, block.start + offset,
                                                   buffer, size));
        }
    }
    return session_answer(MODEL_ID_NOT_FOUND, session_page_ok());
}

session_status session_dispose(session *current)
{
    if (current == NULL) {
        return session_answer(MODEL_INVALID_STATE, session_page_ok());
    }
    page_result page = page_region_destroy(&current->pending_region);
    if (page.status != PAGE_OK) {
        return session_answer(MODEL_RESOURCE_ERROR, page);
    }
    page = page_region_destroy(&current->region);
    if (page.status != PAGE_OK) {
        return session_answer(MODEL_RESOURCE_ERROR, page);
    }
    model_dispose(&current->state);
    return session_answer(MODEL_OK, session_page_ok());
}
