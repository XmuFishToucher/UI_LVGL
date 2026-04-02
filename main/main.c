#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_task_wdt.h"

#include "lvgl.h"
#include "lv_port.h"
#include "iic.h"
#include "xl9555.h"
#include "spi.h"
#include "lcd.h"
#include "uart.h"
#include "ui_matrix.h"

// 测试模式：设置为1启用测试数据生成，0禁用
#define TEST_MODE 0

static void uart_receive_task(void *arg);
static void test_data_task(void *arg);

static volatile uint16_t matrix_data[36];
static volatile bool matrix_updated = false;

void app_main(void)
{
    /* 1. 先初始化 I2C，给 XL9555 用 */
    i2c_obj_t i2c0 = iic_init(I2C_NUM_0);

    /* 2. 初始化 XL9555，否则 LCD_PWR / LCD_RST 无法正常控制 */
    xl9555_init(i2c0);

    /* 3. 初始化 SPI2 总线 */
    spi2_init();

    /* 4. 初始化 LCD */
    lcd_init();

    /* 5. 初始化 LVGL 端口 */
    lv_port_init();

    /* 6. 初始化 UART2 */
    usart_init(115200);
    // UART2 initialized at 115200 bps

    /* 7. 创建矩阵UI */
    ui_matrix_create();

    /* 8. 根据测试模式创建任务 */
#if TEST_MODE
    // TEST MODE ENABLED - Using simulated data
    xTaskCreate(test_data_task, "test_data", 4096, NULL, 3, NULL);
#else
    // NORMAL MODE - Using UART2 for data reception
    xTaskCreate(uart_receive_task, "uart_rx", 4096, NULL, 3, NULL);
#endif

    // 将主任务添加到看门狗监控
    esp_task_wdt_add(NULL);

    /* 8. LVGL 主循环 */
    static uint32_t loop_counter = 0;
    static uint32_t last_matrix_update = 0;

    while (1)
    {
        lv_timer_handler();

        if (matrix_updated)
        {
            uint16_t local_data[36];
            for (int i = 0; i < 36; i++)
            {
                local_data[i] = matrix_data[i];
            }
            ui_matrix_update(local_data);

            // 不显示调试信息（根据用户要求）

            matrix_updated = false;
        }

        // 重置看门狗
        esp_task_wdt_reset();

        loop_counter++;

        // 不显示调试信息（根据用户要求）

        // 短暂延时，让出CPU
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void uart_receive_task(void *arg)
{
    #define PACKET_SIZE (2 + 36*2 + 1 + 2) // 77字节：帧头2 + 数据72 + 校验1 + 帧尾2
    #define CIRCULAR_BUF_SIZE 256  // 环形缓冲区大小
    uint8_t circular_buf[CIRCULAR_BUF_SIZE];
    uint16_t buf_head = 0;  // 新数据写入位置
    uint16_t buf_tail = 0;  // 已处理数据位置
    uint16_t bytes_in_buf = 0;

    // 状态机状态
    typedef enum {
        STATE_WAIT_AA,      // 等待0xAA
        STATE_WAIT_55,      // 等待0x55
        STATE_COLLECT_DATA, // 收集72字节数据
        STATE_COLLECT_CHECKSUM, // 收集1字节校验和
        STATE_COLLECT_CR,   // 等待0x0D
        STATE_COLLECT_LF    // 等待0x0A
    } parser_state_t;

    static parser_state_t state = STATE_WAIT_AA;
    static uint8_t data_buf[72];  // 数据部分缓冲区
    static uint16_t data_index = 0;
    static uint8_t checksum = 0;

    static int total_received = 0;
    static int error_count = 0;

    // UART receive task started

    // 添加当前任务到看门狗监控
    esp_task_wdt_add(NULL);

    while (1)
    {
        // 1. 从UART读取数据到环形缓冲区
        uint8_t temp_buf[64];
        int received = uart_recv_data(temp_buf, sizeof(temp_buf), 50);

        if (received > 0)
        {
            // 将数据放入环形缓冲区
            for (int i = 0; i < received; i++)
            {
                if (bytes_in_buf < CIRCULAR_BUF_SIZE)
                {
                    circular_buf[buf_head] = temp_buf[i];
                    buf_head = (buf_head + 1) % CIRCULAR_BUF_SIZE;
                    bytes_in_buf++;
                }
                else
                {
                    // 缓冲区溢出，丢弃最旧的数据
                    buf_tail = (buf_tail + 1) % CIRCULAR_BUF_SIZE;
                    circular_buf[buf_head] = temp_buf[i];
                    buf_head = (buf_head + 1) % CIRCULAR_BUF_SIZE;
                }
            }

            // 不显示调试信息（根据用户要求）
        }

        // 2. 处理环形缓冲区中的数据
        // 限制每次循环最多处理128个字节，避免长时间占用CPU
        uint16_t bytes_processed = 0;
        const uint16_t max_bytes_per_loop = 128;

        while (bytes_in_buf > 0 && bytes_processed < max_bytes_per_loop)
        {
            uint8_t current_byte = circular_buf[buf_tail];
            buf_tail = (buf_tail + 1) % CIRCULAR_BUF_SIZE;
            bytes_in_buf--;
            bytes_processed++;

            // 每处理32个字节重置一次看门狗
            if ((bytes_processed % 32) == 0)
            {
                esp_task_wdt_reset();
            }

            switch (state)
            {
                case STATE_WAIT_AA:
                    if (current_byte == 0xAA)
                    {
                        state = STATE_WAIT_55;
                    }
                    break;

                case STATE_WAIT_55:
                    if (current_byte == 0x55)
                    {
                        // 找到完整帧头，开始收集数据
                        state = STATE_COLLECT_DATA;
                        data_index = 0;
                        checksum = 0;
                    }
                    else
                    {
                        // 帧头不完整，重新开始
                        state = STATE_WAIT_AA;
                        if (current_byte == 0xAA)
                        {
                            state = STATE_WAIT_55;
                        }
                    }
                    break;

                case STATE_COLLECT_DATA:
                    data_buf[data_index++] = current_byte;
                    checksum += current_byte;

                    if (data_index >= 72)
                    {
                        // 数据收集完成
                        state = STATE_COLLECT_CHECKSUM;
                    }
                    break;

                case STATE_COLLECT_CHECKSUM:
                    // 接收校验和字节（跳过验证）
                    // 注意：checksum已经包含所有数据字节的和
                    // 如果要验证，可以在这里比较
                    state = STATE_COLLECT_CR;
                    break;

                case STATE_COLLECT_CR:
                    if (current_byte == 0x0D)
                    {
                        state = STATE_COLLECT_LF;
                    }
                    else
                    {
                        // 帧尾错误，重新开始（不显示错误信息）
                        error_count++;
                        state = STATE_WAIT_AA;
                    }
                    break;

                case STATE_COLLECT_LF:
                    if (current_byte == 0x0A)
                    {
                        // 成功接收完整数据包
                        // 将数据转换为matrix_data
                        for (int i = 0; i < 36; i++)
                        {
                            uint8_t low_byte = data_buf[i * 2];
                            uint8_t high_byte = data_buf[i * 2 + 1];
                            matrix_data[i] = (high_byte << 8) | low_byte;
                        }

                        matrix_updated = true;
                        total_received++;

                        // 打印解析后的数据（36个值，6x6格式）
                        printf("Packet %d:\n", total_received);
                        for (int row = 0; row < 6; row++)
                        {
                            printf("  ");
                            for (int col = 0; col < 6; col++)
                            {
                                int idx = row * 6 + col;
                                printf("%4u ", matrix_data[idx]);
                            }
                            printf("\n");
                        }
                    }
                    else
                    {
                        // 帧尾错误（不显示错误信息）
                        error_count++;
                    }

                    // 无论成功与否，都重新开始
                    state = STATE_WAIT_AA;
                    break;
            }
        }

        // 重置看门狗
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void test_data_task(void *arg)
{
    printf("Test data task started - generating simulated matrix data\n");

    while (1)
    {
        // 生成测试数据
        static uint16_t test_values[36];
        static uint8_t counter = 0;

        // 简单的测试数据模式
        for (int i = 0; i < 36; i++)
        {
            // 创建一些变化的数据
            test_values[i] = (i * 10 + counter) % 100;
        }

        // 复制到共享数组
        for (int i = 0; i < 36; i++)
        {
            matrix_data[i] = test_values[i];
        }

        // 设置更新标志
        matrix_updated = true;
        counter++;

        printf("Test data generated, counter: %d, first value: %u\n", counter, test_values[0]);

        // 每2秒更新一次
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}