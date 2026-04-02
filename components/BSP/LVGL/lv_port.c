#include "lv_port.h"
#include "lcd.h"
#include "lvgl.h"

#define MY_HOR_RES 320
#define MY_VER_RES 240

static lv_display_t *disp;
static lv_color_t buf1[MY_HOR_RES * 20];

/**********************
 * flush函数（v9版本）
 **********************/
static void my_flush_cb(lv_display_t *disp,
                        const lv_area_t *area,
                        uint8_t *px_map)
{
    int x1 = area->x1;
    int y1 = area->y1;
    int x2 = area->x2;
    int y2 = area->y2;

    // 设置窗口
    lcd_set_window(x1, y1, x2, y2);

    int size = (x2 - x1 + 1) * (y2 - y1 + 1);

    LCD_WR(1);
    lcd_write_data(px_map, size * 2);

    lv_display_flush_ready(disp);
}

/**********************
 * 初始化
 **********************/
void lv_port_init(void)
{
    lv_init();

    lv_display_t *disp = lv_display_create(320, 240);

    lv_display_set_buffers(disp,
                           buf1,
                           NULL,
                           sizeof(buf1),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_display_set_flush_cb(disp, my_flush_cb);
}