#include "lvgl.h"
#include <stdio.h>

// RGB888转RGB565宏
#define RGB888_TO_RGB565(r, g, b) \
    ((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))

#define ROW 6
#define COL 6
#define POINT_NUM 36

static lv_obj_t *cells[POINT_NUM];

// RGB通道交换模式
typedef enum {
    RGB_SWAP_NONE = 0,    // 无交换
    RGB_SWAP_RB,          // 红色↔蓝色交换
    RGB_SWAP_RG,          // 红色↔绿色交换
    RGB_SWAP_GB,          // 绿色↔蓝色交换
    RGB_SWAP_RGB_CYCLE,   // R→G→B→R循环
    RGB_SWAP_RBG_REVERSE  // R→B→G→R反向循环
} rgb_swap_mode_t;

static rgb_swap_mode_t rgb_swap_mode = RGB_SWAP_RBG_REVERSE; // 默认使用反向循环交换模式

// 设置RGB通道交换模式
void ui_matrix_set_rgb_swap(rgb_swap_mode_t mode)
{
    rgb_swap_mode = mode;
    printf("RGB通道交换模式设置为: %d\n", mode);
}

// 应用RGB通道交换
static lv_color_t apply_rgb_swap(lv_color_t color)
{
    uint8_t r = color.red;
    uint8_t g = color.green;
    uint8_t b = color.blue;
    uint8_t r_new = r, g_new = g, b_new = b;

    switch (rgb_swap_mode) {
        case RGB_SWAP_NONE:
            break;
        case RGB_SWAP_RB:
            r_new = b;
            b_new = r;
            break;
        case RGB_SWAP_RG:
            r_new = g;
            g_new = r;
            break;
        case RGB_SWAP_GB:
            g_new = b;
            b_new = g;
            break;
        case RGB_SWAP_RGB_CYCLE:
            r_new = g;
            g_new = b;
            b_new = r;
            break;
        case RGB_SWAP_RBG_REVERSE:
            r_new = b;
            g_new = r;
            b_new = g;
            break;
    }

    return lv_color_make(r_new, g_new, b_new);
}

void ui_matrix_create(void)
{
    int screen_w = 320;
    int screen_h = 240;

    // 设置屏幕背景为白色
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_100, 0);

    // ================== 手图 ==================
    LV_IMG_DECLARE(hand_map);

    lv_obj_t *img = lv_img_create(screen);
    lv_img_set_src(img, &hand_map);
    // 居中
    lv_obj_center(img);

    // ================== 圆点参数（缩小并放在手掌部分） ==================
    // 圆点参数：直径、水平和垂直间距（相同）
    int dot_diameter = 8;           // 圆点直径（进一步缩小）
    int dot_spacing = 2;            // 点与点之间的间距（更紧凑）

    // 点阵总尺寸
    int total_width = COL * dot_diameter + (COL - 1) * dot_spacing;
    int total_height = ROW * dot_diameter + (ROW - 1) * dot_spacing;

    int start_x = 110;
    int start_y = 70;

    for (int i = 0; i < POINT_NUM; i++)
    {
        int r = i / COL;
        int c = i % COL;

        // ⭐ 保留你原来的坐标映射逻辑
        r = ROW - 1 - r;
        c = COL - 1 - c;

        if (r < 3)
        {
            c = COL - 1 - c;
        }

        lv_obj_t *obj = lv_obj_create(screen);

        // 计算圆点位置
        int pos_x = start_x + c * (dot_diameter + dot_spacing);
        int pos_y = start_y + r * (dot_diameter + dot_spacing);

        // 设置圆点大小（正方形，通过半径变成圆形）
        lv_obj_set_size(obj, dot_diameter, dot_diameter);
        lv_obj_set_pos(obj, pos_x, pos_y);

        // 设置圆形（半径设为直径的一半）
        lv_obj_set_style_radius(obj, dot_diameter / 2, 0);

        // 设置初始背景色为黑色（后续会根据数值变化）
        lv_obj_set_style_bg_color(obj, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_100, 0);

        // 移除边框（圆点不需要边框）
        lv_obj_set_style_border_width(obj, 0, 0);

        // 移除阴影和其他可能影响圆形显示的效果
        lv_obj_set_style_shadow_width(obj, 0, 0);
        lv_obj_set_style_outline_width(obj, 0, 0);

        // 将圆点提到最前面
        lv_obj_move_foreground(obj);

        cells[i] = obj;

        if (i == 0) printf("Created dot 0 at position (%d, %d)\n", pos_x, pos_y);
    }
    printf("Hand outline with dot matrix created with %d circular dots\n", POINT_NUM);
}

lv_color_t value_to_lv_color(uint16_t val)
{
    lv_color_t color;
    uint32_t hex_color;
    const char *color_name;
    static int debug_count = 0;

    // 根据用户描述的颜色序列：
    // 值增大：蓝(<20) → 青 → 绿 → 黄 → 紫 → 红(>100)
    // 区间：0-19, 20-39, 40-59, 60-79, 80-99, 100+

    if (val < 20) {
        hex_color = 0x0000FF; // 蓝
        color_name = "蓝";
    }
    else if (val < 40) {
        hex_color = 0x00FFFF; // 青
        color_name = "青";
    }
    else if (val < 60) {
        hex_color = 0x00FF00; // 绿
        color_name = "绿";
    }
    else if (val < 80) {
        hex_color = 0xFFFF00; // 黄
        color_name = "黄";
    }
    else if (val < 100) {
        hex_color = 0xFF00FF; // 紫
        color_name = "紫";
    }
    else {
        hex_color = 0xFF0000; // 红
        color_name = "红";
    }

    color = lv_color_hex(hex_color);

    // 应用RGB通道交换
    lv_color_t color_swapped = apply_rgb_swap(color);

    // 调试信息：显示详细颜色映射
    if (debug_count < 30) {
        // 显示RGB分量
        uint8_t r = (hex_color >> 16) & 0xFF;
        uint8_t g = (hex_color >> 8) & 0xFF;
        uint8_t b = hex_color & 0xFF;

        // 手动RGB888转RGB565
        uint16_t rgb565_manual = RGB888_TO_RGB565(r, g, b);
        uint16_t rgb565_swapped = lv_color_to_u16(color_swapped);

        printf("V:%3u -> %s RGB:0x%06lX (R:%02X G:%02X B:%02X) ",
               val, color_name, hex_color, r, g, b);
        printf("RGB565:手动0x%04X 原始:0x%04X 交换后:0x%04X\n",
               rgb565_manual, lv_color_to_u16(color), rgb565_swapped);

        debug_count++;
    }

    return color_swapped;
}

void ui_matrix_update(uint16_t *cap)
{
    static int update_count = 0;
    update_count++;

    printf("UI Matrix Update #%d\n", update_count);
    printf("First 6 values: ");
    for (int i = 0; i < 6; i++)
    {
        printf("%u ", cap[i]);
    }
    printf("\n");

    for (int i = 0; i < POINT_NUM; i++)
    {
        lv_color_t color = value_to_lv_color(cap[i]);
        lv_obj_set_style_bg_color(cells[i], color, 0);
    }

    // 强制LVGL重绘
    lv_refr_now(NULL);
    printf("UI update completed\n");
}