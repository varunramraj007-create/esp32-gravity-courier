/* storage.c - NVS-backed save data; anything unreadable becomes defaults. */
#include "storage.h"

#include "esp_check.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

#define NVS_NAMESPACE "gcourier"
#define NVS_KEY       "save"

static const char *TAG = "storage";

esp_err_t storage_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition was full or from another version: erasing it");
        ESP_RETURN_ON_ERROR(nvs_flash_erase(), TAG, "erase");
        err = nvs_flash_init();
    }
    return err;
}

void storage_load(save_t *out)
{
    uint8_t buf[SAVE_BYTES];
    size_t len = sizeof buf;
    nvs_handle_t h;
    save_defaults(out);
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        ESP_LOGI(TAG, "no save yet: using defaults");
        return;
    }
    esp_err_t err = nvs_get_blob(h, NVS_KEY, buf, &len);
    nvs_close(h);
    if (err != ESP_OK || !save_decode(buf, len, out))
        ESP_LOGW(TAG, "save missing or damaged (%s): using defaults", esp_err_to_name(err));
}

esp_err_t storage_save(const save_t *s)
{
    uint8_t buf[SAVE_BYTES];
    nvs_handle_t h;
    save_encode(s, buf);
    ESP_RETURN_ON_ERROR(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h), TAG, "open");
    esp_err_t err = nvs_set_blob(h, NVS_KEY, buf, sizeof buf);
    if (err == ESP_OK)
        err = nvs_commit(h);
    nvs_close(h);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "saving failed: %s", esp_err_to_name(err));
    return err;
}
