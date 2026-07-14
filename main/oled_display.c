#include "oled_display.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "driver/i2c.h"

#define OLED_I2C_PORT I2C_NUM_0
#define OLED_SDA_PIN 21
#define OLED_SCL_PIN 22
#define OLED_ADDRESS 0x3C

#define OLED_DISPLAY_WIDTH 128
#define OLED_DISPLAY_HEIGHT 32
#define OLED_DISPLAY_PAGES (OLED_DISPLAY_HEIGHT / 8)
#define OLED_BUFFER_BYTES (OLED_DISPLAY_WIDTH * OLED_DISPLAY_PAGES)

static const char *TAG = "oled";

static bool s_oled_ready = false;
static uint8_t s_oled_buffer[OLED_BUFFER_BYTES];

static esp_err_t oled_write_bytes(const uint8_t *buffer, size_t len, bool is_cmd)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    if (cmd == NULL) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = ESP_OK;

    i2c_master_start(cmd);
    if (i2c_master_write_byte(
            cmd,
            (OLED_ADDRESS << 1) | I2C_MASTER_WRITE,
            true) != ESP_OK) {
        err = ESP_FAIL;
        goto cleanup;
    }

    if (i2c_master_write_byte(cmd, is_cmd ? 0x00 : 0x40, true) != ESP_OK) {
        err = ESP_FAIL;
        goto cleanup;
    }

    if (i2c_master_write(cmd, (uint8_t *)buffer, len, true) != ESP_OK) {
        err = ESP_FAIL;
        goto cleanup;
    }

    i2c_master_stop(cmd);
    err = i2c_master_cmd_begin(
        OLED_I2C_PORT,
        cmd,
        1000 / portTICK_PERIOD_MS);

cleanup:
    i2c_cmd_link_delete(cmd);
    return err;
}

static void oled_write_command(uint8_t cmd)
{
    (void)oled_write_bytes(&cmd, 1, true);
}

static void oled_write_data(const uint8_t *data, size_t len)
{
    (void)oled_write_bytes(data, len, false);
}

static void oled_clear_buffer(void)
{
    memset(s_oled_buffer, 0, sizeof(s_oled_buffer));
}

static void oled_draw_pixel(int x, int y)
{
    if (!s_oled_ready ||
        x < 0 || x >= OLED_DISPLAY_WIDTH ||
        y < 0 || y >= OLED_DISPLAY_HEIGHT) {
        return;
    }

    s_oled_buffer[(y / 8) * OLED_DISPLAY_WIDTH + x] |=
        (uint8_t)(1U << (y % 8));
}

static void oled_draw_char(char ch, int x, int y, int scale)
{
    if (!s_oled_ready) {
        return;
    }

    if (scale < 1) {
        scale = 1;
    }

    if (ch >= 'a' && ch <= 'z') {
        ch = (char)(ch - 'a' + 'A');
    }

    const uint8_t *glyph = NULL;

    switch (ch) {
    case ' ': glyph = (const uint8_t[]){0x00, 0x00, 0x00, 0x00, 0x00}; break;

    case '0': glyph = (const uint8_t[]){0x0E, 0x11, 0x13, 0x15, 0x0E}; break;
    case '1': glyph = (const uint8_t[]){0x04, 0x0C, 0x04, 0x04, 0x0E}; break;
    case '2': glyph = (const uint8_t[]){0x0E, 0x11, 0x01, 0x02, 0x1F}; break;
    case '3': glyph = (const uint8_t[]){0x1F, 0x01, 0x0E, 0x01, 0x1F}; break;
    case '4': glyph = (const uint8_t[]){0x02, 0x06, 0x0A, 0x1F, 0x02}; break;
    case '5': glyph = (const uint8_t[]){0x1F, 0x10, 0x1E, 0x01, 0x1E}; break;
    case '6': glyph = (const uint8_t[]){0x0C, 0x10, 0x1E, 0x11, 0x0E}; break;
    case '7': glyph = (const uint8_t[]){0x1F, 0x01, 0x02, 0x04, 0x08}; break;
    case '8': glyph = (const uint8_t[]){0x0E, 0x11, 0x0E, 0x11, 0x0E}; break;
    case '9': glyph = (const uint8_t[]){0x0E, 0x11, 0x0F, 0x01, 0x0E}; break;

    case '.': glyph = (const uint8_t[]){0x00, 0x00, 0x00, 0x04, 0x04}; break;
    case ':': glyph = (const uint8_t[]){0x00, 0x04, 0x00, 0x04, 0x00}; break;
    case '-': glyph = (const uint8_t[]){0x00, 0x00, 0x1F, 0x00, 0x00}; break;

    case 'A': glyph = (const uint8_t[]){0x0E, 0x11, 0x1F, 0x11, 0x11}; break;
    case 'B': glyph = (const uint8_t[]){0x1E, 0x11, 0x1E, 0x11, 0x1E}; break;
    case 'C': glyph = (const uint8_t[]){0x0E, 0x11, 0x10, 0x11, 0x0E}; break;
    case 'D': glyph = (const uint8_t[]){0x1E, 0x11, 0x11, 0x11, 0x1E}; break;
    case 'E': glyph = (const uint8_t[]){0x1F, 0x10, 0x1E, 0x10, 0x1F}; break;
    case 'F': glyph = (const uint8_t[]){0x1F, 0x10, 0x1E, 0x10, 0x10}; break;
    case 'G': glyph = (const uint8_t[]){0x0E, 0x10, 0x17, 0x11, 0x0E}; break;
    case 'I': glyph = (const uint8_t[]){0x1F, 0x04, 0x04, 0x04, 0x1F}; break;
    case 'L': glyph = (const uint8_t[]){0x10, 0x10, 0x10, 0x10, 0x1F}; break;
    case 'O': glyph = (const uint8_t[]){0x0E, 0x11, 0x11, 0x11, 0x0E}; break;
    case 'P': glyph = (const uint8_t[]){0x1E, 0x11, 0x1E, 0x10, 0x10}; break;
    case 'R': glyph = (const uint8_t[]){0x1E, 0x11, 0x1E, 0x11, 0x11}; break;
    case 'S': glyph = (const uint8_t[]){0x1F, 0x10, 0x0E, 0x01, 0x1F}; break;
    case 'T': glyph = (const uint8_t[]){0x1F, 0x04, 0x04, 0x04, 0x04}; break;
    case 'U': glyph = (const uint8_t[]){0x11, 0x11, 0x11, 0x11, 0x0E}; break;
    case 'W': glyph = (const uint8_t[]){0x11, 0x11, 0x15, 0x15, 0x11}; break;
    case 'Y': glyph = (const uint8_t[]){0x11, 0x11, 0x0A, 0x04, 0x04}; break;

    default:
        return;
    }

    /*
     * Each glyph contains five horizontal rows. Bit 4 is the
     * leftmost pixel and bit 0 is the rightmost pixel.
     */
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col < 5; ++col) {
            if ((glyph[row] & (1U << (4 - col))) == 0) {
                continue;
            }

            for (int dy = 0; dy < scale; ++dy) {
                for (int dx = 0; dx < scale; ++dx) {
                    oled_draw_pixel(
                        x + col * scale + dx,
                        y + row * scale + dy);
                }
            }
        }
    }
}

static void oled_draw_string(int x, int y, const char *str, int scale)
{
    if (!s_oled_ready || str == NULL) {
        return;
    }

    for (int i = 0; str[i] != '\0'; ++i) {
        oled_draw_char(str[i], x + i * (6 * scale), y, scale);
    }
}

static void oled_render(void)
{
    if (!s_oled_ready) {
        return;
    }

    /* Render one 128-byte SSD1306 page at a time. */
    for (int page = 0; page < OLED_DISPLAY_PAGES; ++page) {
        oled_write_command((uint8_t)(0xB0 + page));
        oled_write_command(0x00);
        oled_write_command(0x10);
        oled_write_data(
            &s_oled_buffer[page * OLED_DISPLAY_WIDTH],
            OLED_DISPLAY_WIDTH);
    }
}

void oled_display_init(void)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = OLED_SDA_PIN,
        .scl_io_num = OLED_SCL_PIN,
        .sda_pullup_en = true,
        .scl_pullup_en = true,
        .master.clk_speed = 400000,
    };

    ESP_ERROR_CHECK(i2c_param_config(OLED_I2C_PORT, &conf));
    ESP_ERROR_CHECK(i2c_driver_install(
        OLED_I2C_PORT,
        I2C_MODE_MASTER,
        0,
        0,
        0));

    static const uint8_t init_cmds[] = {
        0xAE,             /* Display off */
        0xD5, 0x80,       /* Display clock divide ratio */
        0xA8, 0x1F,       /* Multiplex ratio: 32 rows */
        0xD3, 0x00,       /* Display offset */
        0x40,             /* Display start line 0 */
        0x8D, 0x14,       /* Enable charge pump */
        0x20, 0x02,       /* Page addressing mode */
        0xA0,             /* Segment remap */
        0xC0,             /* COM output scan direction */
        0xDA, 0x02,       /* COM pins configuration for 128x32 */
        0x81, 0x3F,       /* Contrast */
        0xD9, 0x22,       /* Pre-charge period */
        0xDB, 0x20,       /* VCOMH deselect level */
        0xA4,             /* Resume display from RAM */
        0xA6,             /* Normal display */
        0x2E,             /* Disable scrolling */
        0xAF              /* Display on */
    };

    for (size_t i = 0; i < sizeof(init_cmds); ++i) {
        oled_write_command(init_cmds[i]);
    }

    /* Pixel drawing is enabled only after initialization completes. */
    s_oled_ready = true;
    oled_clear_buffer();
    oled_render();

    ESP_LOGI(
        TAG,
        "OLED initialized on I2C (SDA=%d, SCL=%d)",
        OLED_SDA_PIN,
        OLED_SCL_PIN);
}

void oled_display_clear(void)
{
    if (!s_oled_ready) {
        return;
    }

    oled_clear_buffer();
    oled_render();
}

void oled_display_show_status(const char *line1, const char *line2)
{
    if (!s_oled_ready) {
        return;
    }

    oled_clear_buffer();
    oled_draw_string(0, 0, line1, 2);
    oled_draw_string(0, 16, line2, 2);
    oled_render();
}

void oled_display_show_ip(const char *ip)
{
    if (!s_oled_ready) {
        return;
    }

    oled_clear_buffer();
    oled_draw_string(0, 0, "IP", 2);
    oled_draw_string(0, 16, ip, 1);
    oled_render();
}

bool oled_display_is_ready(void)
{
    return s_oled_ready;
}
