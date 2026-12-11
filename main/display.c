/* display.c - ST7789 240x240 via esp_lcd: strips are drawn into one DMA
 * buffer while the other is being sent, so drawing and SPI overlap. */
#include "display.h"

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdkconfig.h"

#include "draw.h"
#include "render.h"

/* SPI3 (VSPI): its IO_MUX pins are 18/23/5, the defaults, so 80 MHz is in spec.
 * Other pins still work through the GPIO matrix, up to 40 MHz. */
#define LCD_HOST        SPI3_HOST
#define STRIP_LINES     CONFIG_GC_STRIP_LINES
#define STRIP_PIXELS    (SCREEN_W * STRIP_LINES)
#define N_BUFFERS       2

/* bool options set to n are absent from sdkconfig.h, so resolve them here. */
#ifdef CONFIG_GC_INVERT_COLORS
#define INVERT_COLORS   true
#else
#define INVERT_COLORS   false
#endif
#if defined(CONFIG_GC_SPI_MODE_3)
#define SPI_MODE        3
#elif defined(CONFIG_GC_SPI_MODE_0)
#define SPI_MODE        0
#else                   /* auto: modules without CS need mode 3 */
#define SPI_MODE        (CONFIG_GC_PIN_CS < 0 ? 3 : 0)
#endif
#define ST7789_FRCTRL2  0xC6
#define ST7789_TEON     0x35
#define TE_TIMEOUT_MS   20
#define BL_TIMER        LEDC_TIMER_0
#define BL_CHANNEL      LEDC_CHANNEL_0
#define BL_FREQ_HZ      5000
#define BL_MAX_DUTY     1023     /* 10-bit */

static const char *TAG = "display";

static esp_lcd_panel_handle_t s_panel;
static uint16_t *s_buf[N_BUFFERS];
static SemaphoreHandle_t s_free_bufs;   /* counts buffers not in flight */
#define HAS_TE          (CONFIG_GC_PIN_TE >= 0)
#if HAS_TE
static SemaphoreHandle_t s_te;
#endif

static bool IRAM_ATTR on_color_done(esp_lcd_panel_io_handle_t io,
                                    esp_lcd_panel_io_event_data_t *edata, void *ctx)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_free_bufs, &woken);
    return woken == pdTRUE;
}

static esp_err_t init_backlight(void)
{
    if (CONFIG_GC_PIN_BL < 0)
        return ESP_OK;
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .timer_num = BL_TIMER,
        .duty_resolution = LEDC_TIMER_10_BIT, .freq_hz = BL_FREQ_HZ, .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "backlight timer");
    ledc_channel_config_t ch = {
        .gpio_num = CONFIG_GC_PIN_BL, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = BL_CHANNEL, .timer_sel = BL_TIMER, .duty = 0,
    };
    return ledc_channel_config(&ch);
}

#if HAS_TE
static void IRAM_ATTR on_te(void *arg)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_te, &woken);
    if (woken)
        portYIELD_FROM_ISR();
}

static esp_err_t init_te(esp_lcd_panel_io_handle_t io)
{
    s_te = xSemaphoreCreateBinary();
    ESP_RETURN_ON_FALSE(s_te, ESP_ERR_NO_MEM, TAG, "TE semaphore");
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << CONFIG_GC_PIN_TE, .mode = GPIO_MODE_INPUT,
        .intr_type = GPIO_INTR_POSEDGE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&cfg), TAG, "TE gpio");
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)   /* already installed is fine */
        return err;
    ESP_RETURN_ON_ERROR(gpio_isr_handler_add(CONFIG_GC_PIN_TE, on_te, NULL), TAG, "TE isr");
    uint8_t mode = 0;   /* V-blank only */
    return esp_lcd_panel_io_tx_param(io, ST7789_TEON, &mode, 1);
}
#endif /* HAS_TE */

static esp_err_t init_panel(esp_lcd_panel_io_handle_t *io_out)
{
    spi_bus_config_t bus = {
        .sclk_io_num = CONFIG_GC_PIN_SCLK, .mosi_io_num = CONFIG_GC_PIN_MOSI,
        .miso_io_num = -1, .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = STRIP_PIXELS * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "spi bus");
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = CONFIG_GC_PIN_DC, .cs_gpio_num = CONFIG_GC_PIN_CS,
        .pclk_hz = CONFIG_GC_SPI_MHZ * 1000 * 1000, .lcd_cmd_bits = 8, .lcd_param_bits = 8,
        .spi_mode = SPI_MODE, .trans_queue_depth = 10,
        .on_color_trans_done = on_color_done,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, &io_cfg,
                                                 io_out), TAG, "panel io");
    esp_lcd_panel_dev_config_t dev = {
        .reset_gpio_num = CONFIG_GC_PIN_RST, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(*io_out, &dev, &s_panel), TAG, "st7789");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel), TAG, "reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel), TAG, "init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(s_panel, INVERT_COLORS), TAG, "invert");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_set_gap(s_panel, CONFIG_GC_X_GAP, CONFIG_GC_Y_GAP), TAG, "gap");
    uint8_t refresh = CONFIG_GC_PANEL_REFRESH;
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(*io_out, ST7789_FRCTRL2, &refresh, 1), TAG, "frctrl2");
    return esp_lcd_panel_disp_on_off(s_panel, true);
}

esp_err_t display_init(void)
{
    s_free_bufs = xSemaphoreCreateCounting(N_BUFFERS, N_BUFFERS);
    ESP_RETURN_ON_FALSE(s_free_bufs, ESP_ERR_NO_MEM, TAG, "buffer semaphore");
    for (int i = 0; i < N_BUFFERS; i++) {
        s_buf[i] = heap_caps_malloc(STRIP_PIXELS * sizeof(uint16_t), MALLOC_CAP_DMA);
        ESP_RETURN_ON_FALSE(s_buf[i], ESP_ERR_NO_MEM, TAG, "strip buffer %d", i);
    }
    ESP_RETURN_ON_ERROR(init_backlight(), TAG, "backlight");
    esp_lcd_panel_io_handle_t io;
    ESP_RETURN_ON_ERROR(init_panel(&io), TAG, "panel");
#if HAS_TE
    ESP_RETURN_ON_ERROR(init_te(io), TAG, "tearing effect");
#endif
    ESP_LOGI(TAG, "ST7789 ready: SPI %d MHz mode %d, %d-line strips, TE %s",
             CONFIG_GC_SPI_MHZ, SPI_MODE, STRIP_LINES,
             HAS_TE ? "on" : "off");
    return ESP_OK;
}

void display_set_brightness(uint8_t pct)
{
    if (CONFIG_GC_PIN_BL < 0)
        return;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BL_CHANNEL, (uint32_t)pct * BL_MAX_DUTY / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BL_CHANNEL);
}

/* The panel wants big-endian RGB565; the renderer writes native order. */
static void swap_bytes(uint16_t *px, int n)
{
    for (int i = 0; i < n; i++)
        px[i] = (uint16_t)((px[i] >> 8) | (px[i] << 8));
}

void display_draw_frame(const game_t *g, display_stats_t *stats)
{
    static int k;                  /* buffer to use next; carries across frames */
    uint32_t render_us = 0, wait_us = 0;
    int64_t start = esp_timer_get_time();
#if HAS_TE
    xSemaphoreTake(s_te, 0);       /* drop an edge left over from the last frame */
    xSemaphoreTake(s_te, pdMS_TO_TICKS(TE_TIMEOUT_MS));   /* start in step with the panel */
#endif
    for (int y = 0; y < SCREEN_H; y += STRIP_LINES, k ^= 1) {
        int h = SCREEN_H - y < STRIP_LINES ? SCREEN_H - y : STRIP_LINES;
        int64_t t0 = esp_timer_get_time();
        xSemaphoreTake(s_free_bufs, portMAX_DELAY);    /* buffer k no longer in flight */
        int64_t t1 = esp_timer_get_time();
        render_strip(g, y, h, s_buf[k]);
        swap_bytes(s_buf[k], SCREEN_W * h);
        int64_t t2 = esp_timer_get_time();
        /* esp_lcd waits here for the previous strip to finish before CASET/RASET */
        esp_lcd_panel_draw_bitmap(s_panel, 0, y, SCREEN_W, y + h, s_buf[k]);
        int64_t t3 = esp_timer_get_time();
        render_us += (uint32_t)(t2 - t1);
        wait_us += (uint32_t)((t1 - t0) + (t3 - t2));
    }
    if (stats) {
        stats->render_us = render_us;
        stats->wait_us = wait_us;
        stats->frame_us = (uint32_t)(esp_timer_get_time() - start);
    }
}
