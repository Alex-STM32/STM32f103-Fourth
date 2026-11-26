#ifndef __OLED_H
#define __OLED_H

#include "main.h"

/* ============ 软件模拟 I²C 引脚（本次作业分配） ============
 * SCL -> PB8
 * SDA -> PB9
 * 接线：OLED VCC -> 3.3V，GND -> GND，SCL -> PB8，SDA -> PB9
 *
 * 为什么不用 PB0/PB1（第三次作业的接法）：PB0/PB1 是 ADC12_IN8/IN9，
 * 这次要让出来；PB6/PB7 是 TIM4_CH1/CH2，文档明确说别碰 TIM4。
 */
#define OLED_SCL_PORT   GPIOB
#define OLED_SCL_PIN    GPIO_PIN_8
#define OLED_SDA_PORT   GPIOB
#define OLED_SDA_PIN    GPIO_PIN_9

/* 屏幕参数：128x64，页寻址模式，一页 8 行像素，共 8 页 */
#define OLED_WIDTH      128
#define OLED_PAGES      8
#define OLED_CHAR_W     8    /* 8x16 字体每个字符宽 8 像素，占 2 页 */

/* SSD1306 从机地址（7 位地址 + 写位）：
 * 0x78 = 0x3C<<1（A0 接地，绝大多数模块）
 * 0x7A = 0x3D<<1（A0 接 VCC 的模块）
 * 初始化时会自动探测，两个都试一遍。 */
#define OLED_ADDR_PRIMARY  0x78
#define OLED_ADDR_ALT      0x7A

/* 诊断变量：可通过 SWD 读出，用来判断模块有没有应答 */
extern volatile uint8_t  oled_addr_found;
extern volatile uint32_t oled_ack_ok;
extern volatile uint32_t oled_ack_fail;

void OLED_Init(uint8_t sh1106);   /* 0 = SSD1306 序列，1 = SH1106 序列（132 列，右移 2 列） */
void OLED_Clear(void);
void OLED_ShowChar(uint8_t x, uint8_t page, char ch);
void OLED_ShowString(uint8_t x, uint8_t page, const char *str);
void OLED_ClearArea(uint8_t x0, uint8_t page0, uint8_t x1, uint8_t page1);
/* 固定位宽显示数字（不足补 0），x/page 与 ShowString 同一套坐标 */
void OLED_ShowNum(uint8_t x, uint8_t page, uint32_t num, uint8_t len);
/* 诊断用：把 8 页全部填成同一个字节（0xFF=全亮，0x00=全黑） */
void OLED_FillAll(uint8_t pattern);

#endif /* __OLED_H */
