/* Core/common/oled_sh1106.h — renderer for a 128x64 SH1106 OLED */
#ifndef OLED_SH1106_H
#define OLED_SH1106_H

#include <stdbool.h>

bool oled_sh1106_init(void);
void oled_sh1106_clear(void);
void oled_sh1106_write_line(unsigned int line, const char *text);
void oled_sh1106_write_text(unsigned int x, unsigned int y, const char *text);
void oled_sh1106_draw_pixel(unsigned int x, unsigned int y);
void oled_sh1106_draw_rect(unsigned int x, unsigned int y,
                           unsigned int width, unsigned int height);
void oled_sh1106_draw_circle(unsigned int center_x, unsigned int center_y,
                             unsigned int radius);
void oled_sh1106_fill_rect(unsigned int x, unsigned int y,
                           unsigned int width, unsigned int height);
bool oled_sh1106_refresh(void);

#endif /* OLED_SH1106_H */
