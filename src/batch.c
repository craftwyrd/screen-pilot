#include "batch.h"

#include <stdlib.h>
#include <string.h>

static bool dt_grow_array(void **items, size_t *capacity, size_t item_size) {
    size_t next_capacity = *capacity == 0 ? 8 : *capacity * 2;
    void *next_items;

    if (next_capacity < *capacity || next_capacity > SIZE_MAX / item_size) {
        return false;
    }

    next_items = realloc(*items, next_capacity * item_size);
    if (next_items == NULL) {
        return false;
    }

    *items = next_items;
    *capacity = next_capacity;
    return true;
}

bool dt_batch_push(DtHandleBatch *batch, uintptr_t handle) {
    if (batch == NULL || handle == 0) {
        return false;
    }

    if (batch->count == batch->capacity &&
        !dt_grow_array((void **)&batch->items, &batch->capacity, sizeof(*batch->items))) {
        return false;
    }

    batch->items[batch->count++] = handle;
    return true;
}

void dt_batch_clear(DtHandleBatch *batch) {
    if (batch != NULL) {
        batch->count = 0;
    }
}

void dt_batch_dispose(DtHandleBatch *batch) {
    if (batch == NULL) {
        return;
    }

    free(batch->items);
    memset(batch, 0, sizeof(*batch));
}

void dt_batch_prune(DtHandleBatch *batch, DtBatchKeepFn keep, void *context) {
    size_t read_index;
    size_t write_index = 0;

    if (batch == NULL || keep == NULL) {
        return;
    }

    for (read_index = 0; read_index < batch->count; ++read_index) {
        uintptr_t handle = batch->items[read_index];
        if (keep(handle, context)) {
            batch->items[write_index++] = handle;
        }
    }

    batch->count = write_index;
}

void dt_batch_remove(DtHandleBatch *batch, uintptr_t handle) {
    size_t read_index;
    size_t write_index = 0;

    if (batch == NULL || handle == 0) {
        return;
    }

    for (read_index = 0; read_index < batch->count; ++read_index) {
        if (batch->items[read_index] != handle) {
            batch->items[write_index++] = batch->items[read_index];
        }
    }

    batch->count = write_index;
}

uintptr_t dt_batch_reverse_item(const DtHandleBatch *batch, size_t reverse_index) {
    if (batch == NULL || reverse_index >= batch->count) {
        return 0;
    }

    return batch->items[batch->count - reverse_index - 1];
}

DtMonitorState *dt_monitor_store_get_state(
    DtMonitorStore *store,
    const wchar_t *device_name,
    bool create_if_missing
) {
    size_t index;
    DtMonitorState *state;

    if (store == NULL || device_name == NULL || device_name[0] == L'\0') {
        return NULL;
    }

    for (index = 0; index < store->count; ++index) {
        if (wcscmp(store->items[index].device_name, device_name) == 0) {
            return &store->items[index];
        }
    }

    if (!create_if_missing) {
        return NULL;
    }

    if (store->count == store->capacity &&
        !dt_grow_array((void **)&store->items, &store->capacity, sizeof(*store->items))) {
        return NULL;
    }

    state = &store->items[store->count++];
    memset(state, 0, sizeof(*state));
    wcsncpy(state->device_name, device_name, DT_MONITOR_NAME_CAPACITY - 1);
    state->device_name[DT_MONITOR_NAME_CAPACITY - 1] = L'\0';
    return state;
}

DtHandleBatch *dt_monitor_store_get(
    DtMonitorStore *store,
    const wchar_t *device_name,
    bool create_if_missing
) {
    DtMonitorState *state = dt_monitor_store_get_state(
        store, device_name, create_if_missing
    );

    return state == NULL ? NULL : &state->batch;
}

void dt_monitor_store_dispose(DtMonitorStore *store) {
    size_t index;

    if (store == NULL) {
        return;
    }

    for (index = 0; index < store->count; ++index) {
        dt_batch_dispose(&store->items[index].batch);
    }

    free(store->items);
    memset(store, 0, sizeof(*store));
}

void dt_monitor_store_remove_handle(DtMonitorStore *store, uintptr_t handle) {
    size_t index;

    if (store == NULL) {
        return;
    }

    for (index = 0; index < store->count; ++index) {
        dt_batch_remove(&store->items[index].batch, handle);
    }
}
