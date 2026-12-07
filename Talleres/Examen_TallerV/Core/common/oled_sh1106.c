// Dibuja texto y gráficos en el framebuffer del OLED SH1106.
#include <stddef.h>
#include <stdint.h>
#include "stm32f4xx_hal.h"
#include "fonts.h"
#include "i2c_bus.h"
#include "oled_sh1106.h"

#define OLED_WIDTH       128U
#define OLED_HEIGHT      64U
#define OLED_PAGES       (OLED_HEIGHT / 8U)
#define OLED_ADDRESS_1   0x3CU
#define OLED_ADDRESS_2   0x3DU
#define OLED_COLUMN_OFFSET 2U

static uint8_t framebuffer[OLED_PAGES * OLED_WIDTH];
static uint8_t oled_address = OLED_ADDRESS_1;
static bool oled_ready = false;

static const uint8_t *glyph_for(char character)
{
    unsigned int character_index;

    if ((character < ' ') || (character > '~')) {
        character = '?';
    }
    character_index = (unsigned int)(character - ' ') * Font12.Height;
    return &Font12.table[character_index];
}

static void set_pixel(unsigned int x, unsigned int y)
{
    unsigned int page;
    uint8_t bit;

    if ((x >= OLED_WIDTH) || (y >= OLED_HEIGHT)) {
        return;
    }
    page = y / 8U;
    bit = (uint8_t)(1U << (y % 8U));
    framebuffer[(page * OLED_WIDTH) + x] |= bit;
}

static void set_pixel_signed(int32_t x, int32_t y)
{
    if ((x >= 0) && (y >= 0) && (x < (int32_t)OLED_WIDTH) &&
        (y < (int32_t)OLED_HEIGHT)) {
        set_pixel((unsigned int)x, (unsigned int)y);
    }
}

void oled_sh1106_draw_pixel(unsigned int x, unsigned int y)
{
    set_pixel(x, y);
}

void oled_sh1106_draw_rect(unsigned int x, unsigned int y,
                           unsigned int width, unsigned int height)
{
    unsigned int offset;

    if ((width == 0U) || (height == 0U)) {
        return;
    }
    for (offset = 0U; offset < width; offset++) {
        set_pixel(x + offset, y);
        set_pixel(x + offset, y + height - 1U);
    }
    for (offset = 0U; offset < height; offset++) {
        set_pixel(x, y + offset);
        set_pixel(x + width - 1U, y + offset);
    }
}

void oled_sh1106_draw_circle(unsigned int center_x, unsigned int center_y,
                             unsigned int radius)
{
    int32_t x = (int32_t)radius;
    int32_t y = 0;
    int32_t error = 1 - (int32_t)radius;
    int32_t cx = (int32_t)center_x;
    int32_t cy = (int32_t)center_y;

    while (x >= y) {
        set_pixel_signed(cx + x, cy + y);
        set_pixel_signed(cx + y, cy + x);
        set_pixel_signed(cx - y, cy + x);
        set_pixel_signed(cx - x, cy + y);
        set_pixel_signed(cx - x, cy - y);
        set_pixel_signed(cx - y, cy - x);
        set_pixel_signed(cx + y, cy - x);
        set_pixel_signed(cx + x, cy - y);
        y++;
        if (error < 0) {
            error += (2 * y) + 1;
        } else {
            x--;
            error += (2 * (y - x)) + 1;
        }
    }
}

void oled_sh1106_fill_rect(unsigned int x, unsigned int y,
                           unsigned int width, unsigned int height)
{
    unsigned int row;
    unsigned int column;

    for (row = 0U; row < height; row++) {
        for (column = 0U; column < width; column++) {
            set_pixel(x + column, y + row);
        }
    }
}

void oled_sh1106_write_text(unsigned int x, unsigned int y, const char *text)
{
    unsigned int char_index;

    if (text == NULL) {
        return;
    }
    for (char_index = 0U; (text[char_index] != '\0') &&
         (x + (char_index * (Font12.Width + 1U)) < OLED_WIDTH); char_index++) {
        const uint8_t *glyph = glyph_for(text[char_index]);
        unsigned int row;
        unsigned int column;

        for (row = 0U; row < Font12.Height; row++) {
            for (column = 0U; column < Font12.Width; column++) {
                if ((glyph[row] & (uint8_t)(1U << (7U - column))) != 0U) {
                    set_pixel(x + (char_index * (Font12.Width + 1U)) + column,
                              y + row);
                }
            }
        }
    }
}

static bool send_command(uint8_t command)
{
    uint8_t packet[2] = {0x00U, command};
    return i2c_bus_write(oled_address, packet, (uint16_t)sizeof packet);
}

bool oled_sh1106_init(void)
{
    static const uint8_t init_sequence[] = {
        0xAEU, 0xD5U, 0x80U, 0xA8U, 0x3FU, 0xD3U, 0x00U, 0x40U,
        0xADU, 0x8BU, 0xA1U, 0xC8U, 0xDAU, 0x12U, 0x81U, 0xBFU,
        0xD9U, 0x22U, 0xDBU, 0x40U, 0x32U, 0xA4U, 0xA6U
    };
    uint8_t command_packet[sizeof init_sequence + 1U];
    unsigned int index;

    if (i2c_bus_probe(OLED_ADDRESS_1)) {
        oled_address = OLED_ADDRESS_1;
    } else if (i2c_bus_probe(OLED_ADDRESS_2)) {
        oled_address = OLED_ADDRESS_2;
    } else {
        oled_ready = false;
        return false;
    }
    HAL_Delay(100U); // Solicita a HAL la operación indicada para el periférico.
    // Envía el comando y sus parámetros en un solo flujo; insertar otro byte 0x00
// haría que el controlador interpretara el parámetro como datos.
    command_packet[0] = 0x00U;
    for (index = 0U; index < sizeof init_sequence; index++) {
        command_packet[index + 1U] = init_sequence[index];
    }
    if (!i2c_bus_write(oled_address, command_packet,
                       (uint16_t)sizeof command_packet)) {
        oled_ready = false;
        return false;
    }
    oled_ready = true;
    oled_sh1106_clear();
    if (!oled_sh1106_refresh()) {
        oled_ready = false;
        return false;
    }
    HAL_Delay(100U); // Solicita a HAL la operación indicada para el periférico.
    if (!send_command(0xAFU)) {
        oled_ready = false;
        return false;
    }
    HAL_Delay(100U); // Solicita a HAL la operación indicada para el periférico.
    return true;
}

void oled_sh1106_clear(void)
{
    unsigned int index;
    for (index = 0U; index < sizeof framebuffer; index++) {
        framebuffer[index] = 0U;
    }
}

void oled_sh1106_write_line(unsigned int line, const char *text)
{
    unsigned int y_start;
    unsigned int char_index;
    unsigned int x;
    unsigned int y;

    if ((line >= 5U) || (text == NULL)) {
        return;
    }
    y_start = line * 12U;
    for (y = y_start; y < (y_start + 12U); y++) {
        for (x = 0U; x < OLED_WIDTH; x++) {
            unsigned int page = y / 8U;
            uint8_t bit = (uint8_t)(1U << (y % 8U));
            framebuffer[(page * OLED_WIDTH) + x] &= (uint8_t)~bit;
        }
    }
    for (char_index = 0U; (char_index < 16U) && (text[char_index] != '\0'); char_index++) {
        const uint8_t *glyph = glyph_for(text[char_index]);
        unsigned int row;
        unsigned int column;
        unsigned int x_start = char_index * (Font12.Width + 1U);

        for (row = 0U; row < Font12.Height; row++) {
            for (column = 0U; column < Font12.Width; column++) {
                if ((glyph[row] & (uint8_t)(1U << (7U - column))) != 0U) {
                    set_pixel(x_start + column, y_start + row);
                }
            }
        }
    }
}

bool oled_sh1106_refresh(void)
{
    uint8_t packet[129];
    unsigned int page;

    if (!oled_ready) {
        return false;
    }
    packet[0] = 0x40U;
    for (page = 0U; page < OLED_PAGES; page++) {
        unsigned int index;
        if (!send_command((uint8_t)(0xB0U | page)) ||
            !send_command((uint8_t)(0x00U | (OLED_COLUMN_OFFSET & 0x0FU))) ||
            !send_command((uint8_t)(0x10U | (OLED_COLUMN_OFFSET >> 4U)))) {
            return false;
        }
        for (index = 0U; index < OLED_WIDTH; index++) {
            packet[index + 1U] = framebuffer[(page * OLED_WIDTH) + index];
        }
        if (!i2c_bus_write(oled_address, packet, (uint16_t)sizeof packet)) {
            return false;
        }
    }
    return true;
}
