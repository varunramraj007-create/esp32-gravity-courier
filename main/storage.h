/* storage.h - save data in NVS (namespace "gcourier", blob "save"). */
#ifndef STORAGE_H
#define STORAGE_H

#include "esp_err.h"
#include "save.h"

esp_err_t storage_init(void);
void storage_load(save_t *out);            /* defaults if missing or bad */
esp_err_t storage_save(const save_t *s);

#endif /* STORAGE_H */
