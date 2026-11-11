#ifndef CURRENT_MONITOR_DESKTOP_BATCH_H
#define CURRENT_MONITOR_DESKTOP_BATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>

#include "toggle_state.h"

#define DT_MONITOR_NAME_CAPACITY 32

typedef struct DtHandleBatch {
    uintptr_t *items;
    size_t count;
    size_t capacity;
} DtHandleBatch;

typedef struct DtMonitorState {
    wchar_t device_name[DT_MONITOR_NAME_CAPACITY];
    DtHandleBatch batch;
    DtToggleState toggle_state;
} DtMonitorState;

typedef struct DtMonitorStore {
    DtMonitorState *items;
    size_t count;
    size_t capacity;
} DtMonitorStore;

typedef bool (*DtBatchKeepFn)(uintptr_t handle, void *context);

bool dt_batch_push(DtHandleBatch *batch, uintptr_t handle);
void dt_batch_clear(DtHandleBatch *batch);
void dt_batch_dispose(DtHandleBatch *batch);
void dt_batch_prune(DtHandleBatch *batch, DtBatchKeepFn keep, void *context);
void dt_batch_remove(DtHandleBatch *batch, uintptr_t handle);
uintptr_t dt_batch_reverse_item(const DtHandleBatch *batch, size_t reverse_index);

DtHandleBatch *dt_monitor_store_get(
    DtMonitorStore *store,
    const wchar_t *device_name,
    bool create_if_missing
);
DtMonitorState *dt_monitor_store_get_state(
    DtMonitorStore *store,
    const wchar_t *device_name,
    bool create_if_missing
);
void dt_monitor_store_dispose(DtMonitorStore *store);
void dt_monitor_store_remove_handle(DtMonitorStore *store, uintptr_t handle);

#endif
