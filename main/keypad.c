/* keypad.c - read the buttons as BTN_* bits. */
#include "keypad.h"

#include "driver/gpio.h"
#include "sdkconfig.h"

#include "buttons.h"

static const struct { int pin; uint8_t bit; } KEYS[] = {
    { CONFIG_GC_PIN_UP, BTN_UP },       { CONFIG_GC_PIN_DOWN, BTN_DOWN },
    { CONFIG_GC_PIN_LEFT, BTN_LEFT },   { CONFIG_GC_PIN_RIGHT, BTN_RIGHT },
    { CONFIG_GC_PIN_A, BTN_A },         { CONFIG_GC_PIN_B, BTN_B },
    { CONFIG_GC_PIN_START, BTN_START },
};
#define N_KEYS (sizeof KEYS / sizeof KEYS[0])

esp_err_t keypad_init(void)
{
    uint64_t mask = 0;
    for (unsigned i = 0; i < N_KEYS; i++)
        mask |= 1ULL << KEYS[i].pin;
    gpio_config_t cfg = {
        .pin_bit_mask = mask, .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&cfg);
}

uint8_t keypad_read(void)
{
    uint8_t bits = 0;
    for (unsigned i = 0; i < N_KEYS; i++)
        if (gpio_get_level(KEYS[i].pin) == 0)
            bits |= KEYS[i].bit;
    return bits;
}
