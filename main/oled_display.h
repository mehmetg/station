#ifndef OLED_DISPLAY_H
#define OLED_DISPLAY_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void oled_display_init(void);
void oled_display_clear(void);
void oled_display_show_status(const char *line1, const char *line2);
void oled_display_show_ip(const char *ip);
bool oled_display_is_ready(void);

#ifdef __cplusplus
}
#endif

#endif
