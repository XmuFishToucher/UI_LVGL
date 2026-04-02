#ifndef __UI_MATRIX_H__
#define __UI_MATRIX_H__

#include <stdint.h>

// ================== 参数定义 ==================
#define UI_MATRIX_ROW        6
#define UI_MATRIX_COL        6
#define UI_MATRIX_POINT_NUM  (UI_MATRIX_ROW * UI_MATRIX_COL)

// ================== 接口函数 ==================

/**
 * @brief 创建6×6矩阵UI
 */
void ui_matrix_create(void);

/**
 * @brief 更新矩阵颜色
 * @param cap 36个点的数据数组
 */
void ui_matrix_update(uint16_t *cap);

// ================== RGB通道交换配置 ==================

// RGB通道交换模式
typedef enum {
    RGB_SWAP_NONE = 0,    // 无交换
    RGB_SWAP_RB,          // 红色↔蓝色交换
    RGB_SWAP_RG,          // 红色↔绿色交换
    RGB_SWAP_GB,          // 绿色↔蓝色交换
    RGB_SWAP_RGB_CYCLE,   // R→G→B→R循环
    RGB_SWAP_RBG_REVERSE  // R→B→G→R反向循环
} rgb_swap_mode_t;

/**
 * @brief 设置RGB通道交换模式
 * @param mode 交换模式
 */
void ui_matrix_set_rgb_swap(rgb_swap_mode_t mode);

#endif