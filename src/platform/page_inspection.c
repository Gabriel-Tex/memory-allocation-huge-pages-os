#define _GNU_SOURCE
#include "page_inspection.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int page_flag_present(const char *line, const char *flag)
{
    size_t length = strlen(flag);
    const char *cursor = line;
    while ((cursor = strchr(cursor, ' ')) != NULL) {
        ++cursor;
        if (strncmp(cursor, flag, length) == 0 &&
            (cursor[length] == ' ' || cursor[length] == '\n' || cursor[length] == '\0')) {
            return 1;
        }
    }
    return 0;
}

page_inspection page_region_inspect_stream(const page_region *region, FILE *stream)
{
    page_inspection result = {.status = PAGE_INSPECT_INVALID};
    if (region == NULL || region->data == NULL || region->mapped_size == 0 ||
        stream == NULL || (region->mode != PAGE_MODE_NORMAL && region->mode != PAGE_MODE_HUGE)) {
        return result;
    }
    uintptr_t target = (uintptr_t)region->data;
    if (region->mapped_size > UINTPTR_MAX - target) return result;
    uintptr_t target_end = target + region->mapped_size;
    char *line = NULL;
    size_t capacity = 0;
    int found = 0;
    int kernel_seen = 0, mmu_seen = 0, flags_seen = 0;
    while (getline(&line, &capacity, stream) != -1) {
        unsigned long long start, end;
        char permissions;
        if (sscanf(line, "%llx-%llx %c", &start, &end, &permissions) == 3) {
            if (found) break;
            if (start <= target && end >= target_end) found = 1;
            continue;
        }
        if (!found) continue;
        size_t kilobytes;
        if (sscanf(line, "KernelPageSize: %zu kB", &kilobytes) == 1) {
            if (kilobytes > SIZE_MAX / 1024) break;
            result.kernel_page_size = kilobytes * 1024;
            kernel_seen = 1;
        } else if (sscanf(line, "MMUPageSize: %zu kB", &kilobytes) == 1) {
            if (kilobytes > SIZE_MAX / 1024) break;
            result.mmu_page_size = kilobytes * 1024;
            mmu_seen = 1;
        } else if (strncmp(line, "VmFlags:", 8) == 0) {
            result.has_ht = page_flag_present(line + 8, "ht");
            result.has_nh = page_flag_present(line + 8, "nh");
            flags_seen = 1;
        }
    }
    int read_error = ferror(stream);
    int saved_errno = errno;
    free(line);
    if (read_error) {
        result.status = PAGE_INSPECT_IO;
        result.system_errno = saved_errno != 0 ? saved_errno : EIO;
    } else if (!found) {
        result.status = PAGE_INSPECT_NOT_FOUND;
    } else if (!kernel_seen || !mmu_seen || !flags_seen ||
               result.kernel_page_size == 0 || result.mmu_page_size == 0) {
        result.status = PAGE_INSPECT_INCOMPLETE;
    } else if ((region->mode == PAGE_MODE_NORMAL &&
                (result.kernel_page_size != 4096 || result.mmu_page_size != 4096 ||
                 result.has_ht || !result.has_nh)) ||
               (region->mode == PAGE_MODE_HUGE &&
                (result.kernel_page_size != 2u * 1024u * 1024u ||
                 result.mmu_page_size != 2u * 1024u * 1024u ||
                 !result.has_ht))) {
        result.status = PAGE_INSPECT_MISMATCH;
    } else {
        result.status = PAGE_INSPECT_OK;
    }
    return result;
}

page_inspection page_region_inspect(const page_region *region)
{
    page_inspection result = {.status = PAGE_INSPECT_IO};
    FILE *stream = fopen("/proc/self/smaps", "r");
    if (stream == NULL) {
        result.system_errno = errno;
        return result;
    }
    result = page_region_inspect_stream(region, stream);
    if (fclose(stream) != 0 && result.status == PAGE_INSPECT_OK) {
        result.status = PAGE_INSPECT_IO;
        result.system_errno = errno;
    }
    return result;
}

const char *page_inspect_reason(page_inspect_status status)
{
    switch (status) {
    case PAGE_INSPECT_OK: return "mapeamento confirmado";
    case PAGE_INSPECT_INVALID: return "região inválida";
    case PAGE_INSPECT_IO: return "falha ao ler /proc/self/smaps";
    case PAGE_INSPECT_NOT_FOUND: return "mapeamento não encontrado em /proc/self/smaps";
    case PAGE_INSPECT_INCOMPLETE: return "dados de página incompletos em /proc/self/smaps";
    case PAGE_INSPECT_MISMATCH: return "tamanho ou indicadores de página incompatíveis com o modo";
    }
    return "resultado de inspeção desconhecido";
}
