/* buzzer.c - 50% duty square wave at the note's frequency. */
#include "buzzer.h"

#include "driver/ledc.h"
#include "esp_check.h"
#include "sdkconfig.h"

#define BZ_TIMER     LEDC_TIMER_1
#define BZ_CHANNEL   LEDC_CHANNEL_1
#define BZ_HALF_DUTY 512        /* of 1024 (10-bit) */
#define BZ_IDLE_HZ   2000

static const char *TAG = "buzzer";
static int s_ready;

esp_err_t buzzer_init(void)
{
    if (CONFIG_GC_PIN_BUZZER < 0)
        return ESP_OK;
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .timer_num = BZ_TIMER,
        .duty_resolution = LEDC_TIMER_10_BIT, .freq_hz = BZ_IDLE_HZ, .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "timer");
    ledc_channel_config_t ch = {
        .gpio_num = CONFIG_GC_PIN_BUZZER, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = BZ_CHANNEL, .timer_sel = BZ_TIMER, .duty = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&ch), TAG, "channel");
    s_ready = 1;
    return ESP_OK;
}

void buzzer_tone(void *ctx, uint16_t hz)
{
    (void)ctx;
    if (!s_ready)
        return;
    if (hz == 0) {
        ledc_set_duty(LEDC_LOW_SPEED_MODE, BZ_CHANNEL, 0);
    } else {
        ledc_set_freq(LEDC_LOW_SPEED_MODE, BZ_TIMER, hz);
        ledc_set_duty(LEDC_LOW_SPEED_MODE, BZ_CHANNEL, BZ_HALF_DUTY);
    }
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BZ_CHANNEL);
}
