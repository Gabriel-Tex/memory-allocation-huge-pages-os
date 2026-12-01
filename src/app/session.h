#ifndef SESSION_H
#define SESSION_H

#include "core/allocation.h"
#include "core/compaction.h"
#include "core/query.h"
#include "core/release.h"
#include "platform/page_region.h"

typedef enum {
    SESSION_FIRST,
    SESSION_BEST,
    SESSION_WORST,
    SESSION_NEXT
} session_fit;

typedef enum {
    SESSION_COMPACT_END,
    SESSION_COMPACT_INIT,
    SESSION_COMPACT_OPT
} session_compact_option;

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

typedef struct {
    compaction_result compaction;
    page_result page;
} session_compaction_result;

/* Uma sessão zerada usa páginas normais; o modo é fixado antes do primeiro init. */
session_status session_init_memory(session *current, int64_t size);
session_allocation_result session_allocate(session *current, int64_t size, session_fit fit);
release_result session_release_by_id(session *current, int64_t id);
release_result session_release_by_address(session *current, int64_t address);
/* O chamador libera compaction.movements com compaction_result_dispose. */
session_compaction_result session_compact(session *current, session_compact_option option);
model_status session_query_show(const session *current, query_view *view);
model_status session_query_stats(const session *current, query_statistics *statistics);
session_status session_read_active(const session *current, int64_t id,
                                   size_t offset, void *buffer, size_t size);
session_status session_dispose(session *current);
session_status session_restore(session *current, const model_state *snapshot);
unsigned char session_pattern_byte(uint64_t id, size_t offset);

#endif
