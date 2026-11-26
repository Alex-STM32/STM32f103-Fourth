/**
  ******************************************************************************
  * @file    servo.c
  * @brief   SG90（180° 型）角度 -> CCR 换算与 50Hz PWM 输出
  *
  * 前提：TIM2_CH1（PA0）已配成
  *        PSC = 71   -> 72MHz / (71+1) = 1MHz，1 个计数 = 1µs
  *        ARR = 19999-> 20000 个计数 = 20ms = 50Hz
  * 于是 CCR 的数值就等于脉宽的微秒数，角度换算只剩一次线性插值。
  ******************************************************************************
  */

#include "servo.h"

/* htim2 定义在 main.c 里，CubeMX 不会往 main.h 里放 extern，这里自己声明 */
extern TIM_HandleTypeDef htim2;

/**
  * @brief  角度 -> 比较寄存器值
  * @param  angle 目标角度（度），负数或超 180 的一律当越界处理
  * @retval CCR 值（1 计数 = 1µs，所以单位也是微秒）
  *
  * 两层限幅：
  *   1) 角度先收进 2°~178°（文档 TODO 1 要求的两端各留 2°）
  *   2) 结果再夹在 550~2450 之间
  * 为什么要第二层：名义上 0°=500µs、180°=2500µs，但真实的 SG90 行程比标称窄，
  * 打满会“咔咔”顶限位、堵转发热。550~2450 对绝大多数 SG90 都不顶。
  *   550µs 对应 4.5°，比 2° 余量更保守，所以 0° 输入最终落在 550 —— 正是文档
  *   “代进去看是不是落在 550 附近”想要的结果。
  */
uint16_t AngleToCCR(float angle)
{
  float    us;
  uint16_t ccr;

  if (angle < SERVO_ANGLE_MIN) angle = SERVO_ANGLE_MIN;
  if (angle > SERVO_ANGLE_MAX) angle = SERVO_ANGLE_MAX;

  /* 500µs(0°) + (angle/180)*2000µs，两端名义值是 500 / 2500 */
  us  = 500.0f + angle / 180.0f * 2000.0f;
  ccr = (uint16_t)(us + 0.5f);          /* 四舍五入，0.5µs 不影响舵机 */

  if (ccr < SERVO_CCR_MIN) ccr = SERVO_CCR_MIN;
  if (ccr > SERVO_CCR_MAX) ccr = SERVO_CCR_MAX;

  return ccr;
}

/**
  * @brief  写 CCR 并输出到 PA0
  * @note   TIM2 的 CCR 是影子寄存器（HAL 在 PWM 模式下开了 OCxPE），
  *         新值在下一个更新事件（每个 PWM 周期末尾）才真正生效，
  *         所以不会在某个周期里蹦出半截脉宽。
  */
void Servo_SetAngle(float angle)
{
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, AngleToCCR(angle));
}

/**
  * @brief  启动 PWM 并先给中位
  * @note   上电时 CCR 的初值就是 1500（CubeMX 里填的），这里再显式写一次，
  *         保证从第一个周期起就是 1.5ms 中位，不会一上电冲到 0°。
  */
void Servo_Init(void)
{
  Servo_SetAngle(90.0f);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
}
