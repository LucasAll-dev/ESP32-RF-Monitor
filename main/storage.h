#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

typedef enum {
 STORAGE_LOG, STORAGE_WIFI, STORAGE_BLE, STORAGE_RF, STORAGE_DIAGNOSTIC,
 STORAGE_CATEGORY_COUNT
} storage_category_t;

typedef struct {
 size_t total, used, available;
 unsigned dropped_events;
} storage_info_t;

/* Mount never formats. Retry is safe when the partition is unavailable. */
void storage_probe(void);
bool storage_ready(void);
const char *storage_state(void);
esp_err_t storage_info(storage_info_t *info);
void storage_info_refresh(void);
esp_err_t storage_cached_info(storage_info_t *info);
/* Names contain 1..20 ASCII letters, digits, '_' or '-'. The seed /probe.txt
 * is outside the managed namespace and cannot be accessed by these APIs. */
esp_err_t storage_read(storage_category_t category,const char *name,void *buf,size_t capacity,size_t *read);
esp_err_t storage_write(storage_category_t category,const char *name,const void *buf,size_t size);
esp_err_t storage_append(storage_category_t category,const char *name,const void *buf,size_t size);
esp_err_t storage_delete(storage_category_t category,const char *name);
/* Events are queued without flash I/O. Call flush periodically from a worker. */
void storage_event(const char *event);
void storage_flush_due(void);
void storage_recent(char *out,size_t size);

void storage_self_test(void);
const char *storage_test_state(void);
