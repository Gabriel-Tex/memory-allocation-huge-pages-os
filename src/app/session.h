#ifndef SESSION_H
#define SESSION_H

#include "core/allocation.h"
#include "core/release.h"
#include "platform/page_region.h"

typedef enum {
    SESSION_FIRST,
    SESSION_BEST,
    SESSION_WORST,
    SESSION_NEXT
} session_fit;

typedef struct {
    model_state state;
    page_region region;
    page_region pending_region;
    page_mode mode;
} session;

typedef struct {
    model_status model_status;
    page_result page;
} session_status;

typedef struct {
    allocation_result allocation;
    page_result page;
} session_allocation_result;

/* Uma sessão zerada usa páginas normais; o modo é fixado antes do primeiro init. */
session_status session_init_memory(session *current, int64_t size);
session_allocation_result session_allocate(session *current, int64_t size, session_fit fit);
release_result session_release_by_id(session *current, int64_t id);
release_result session_release_by_address(session *current, int64_t address);
session_status session_read_active(const session *current, int64_t id,
                                   size_t offset, void *buffer, size_t size);
session_status session_dispose(session *current);
unsigned char session_pattern_byte(uint64_t id, size_t offset);

#endif
