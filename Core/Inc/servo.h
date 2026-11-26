#ifndef __SERVO_H
#define __SERVO_H

#include "main.h"

/* ============ 前提：TIM2 已配成 1 个计数 = 1µs ============
 * PSC = 71  -> 72MHz / 72 = 1MHz，1 count = 1µs
 * ARR = 19999 -> 20000µs = 20ms = 50Hz
 * 所以这里 CCR 的数值直接就是脉宽的微秒数，换算全变整数。
 */
#define SERVO_CCR_MIN      550U    /* 0.55ms：名义 0° 是 500，留 4.5° 余量 */
#define SERVO_CCR_MID      1500U   /* 1.50ms：90° 中位 */
#define SERVO_CCR_MAX      2450U   /* 2.45ms：名义 180° 是 2500，同样留余量 */

/* 角度有效区间：两端各收 2°（文档 TODO 1 的要求） */
#define SERVO_ANGLE_MIN    2.0f
#define SERVO_ANGLE_MAX    178.0f

/* 角度 -> CCR：先按 2°~178° 收角度，再按 550~2450 收脉宽，双重限幅 */
uint16_t AngleToCCR(float angle);

/* 把 CCR 写进 TIM2_CH1 的比较寄存器（影子寄存器，下个更新事件生效） */
void Servo_SetAngle(float angle);

/* 启动 PWM 并先给中位，避免上电瞬间冲到限位 */
void Servo_Init(void);

#endif /* __SERVO_H */
