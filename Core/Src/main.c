/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "oled.h"
#include "servo.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
/* 当前目标角度：序列跑完后停在 90°，按键在此基础上加减 */
static float   g_angle = 90.0f;
/* 上一轮按键确认结果，用来做“按下沿”判断，按住不放不会连发 */
static uint8_t k1_prev = 0;
static uint8_t k2_prev = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* 坐标换算：驱动层用像素坐标（x 是像素列 0~127，page 是页 0~7），
 * 这里换成“第几列 / 第几行”的写法，和文档的 1、9、12 这种编号对齐。
 * 8x16 字体：一个字符宽 8 像素、高 16 像素（占 2 页）。 */
#define COL(c)  ((uint8_t)(((c) - 1) * OLED_CHAR_W))   /* 第 1~16 列 */
#define ROW(r)  ((uint8_t)(((r) - 1) * 2))             /* 第 1~4 行  */

/* ---------- printf 重定向到 USART1 ----------
 * CubeMX 的 syscalls.c 里 _write 是 weak 的，它内部又转调 __io_putchar，
 * picolibc 的 printf 还可能走 write 别名，所以两个都实现，把所有路径堵死。
 * 阻塞发送：一次几十个字节，115200 下不到 4ms，1 秒才发一次，够用。 */
int __io_putchar(int ch)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, 100);
  return ch;
}

int _write(int fd, char *ptr, int len)
{
  (void)fd;
  HAL_UART_Transmit(&huart1, (uint8_t *)ptr, (uint16_t)len, 100);
  return len;
}

/* ---------- OLED 三行 + 串口同步 ----------
 * 只在该刷新的时候调用（角度变了 / 序列走到下一个点），
 * 不在主循环里反复刷：软件 I²C 全屏刷新要几十毫秒，反复刷会明显闪。
 * 每行只改自己那几个字符，固定位宽，不会留下上一帧的残影。 */
static void ShowAll(float target)
{
  uint16_t ccr = AngleToCCR(target);

  /* 第 1 行：Target:090deg（位宽固定 3 位，不足补 0） */
  OLED_ShowString(COL(1),  ROW(1), "Target:");
  OLED_ShowNum   (COL(9),  ROW(1), (uint32_t)target, 3);
  OLED_ShowString(COL(12), ROW(1), "deg");

  /* 第 2 行：CCR   :1500（实际写进寄存器的值，已含两端限幅） */
  OLED_ShowString(COL(1),  ROW(2), "CCR   :");
  OLED_ShowNum   (COL(9),  ROW(2), ccr, 4);

  /* 第 3 行：Pulse :1.500ms（整数 + 小数拆开显示，避开浮点 printf） */
  OLED_ShowString(COL(1),  ROW(3), "Pulse :");
  OLED_ShowNum   (COL(9),  ROW(3), (uint32_t)(ccr / 1000U), 1);
  OLED_ShowString(COL(10), ROW(3), ".");
  OLED_ShowNum   (COL(11), ROW(3), (uint32_t)(ccr % 1000U), 3);
  OLED_ShowString(COL(14), ROW(3), "ms");

  /* 串口打同样内容，方便和屏上逐字核对 */
  printf("Target=%3u deg  CCR=%4u  Pulse=%u.%03ums\r\n",
         (unsigned)target, (unsigned)ccr,
         (unsigned)(ccr / 1000U), (unsigned)(ccr % 1000U));
}

/* ---------- 进阶 A：按键消抖 ----------
 * 上拉输入、按下为低。读到低电平后等 20ms 再读一次，还低才算真按下。
 * 机械按键按下瞬间会有 5~20ms 的抖动，不消抖会被当成好几次按下。 */
static uint8_t Key_Confirm(GPIO_TypeDef *port, uint16_t pin)
{
  if (HAL_GPIO_ReadPin(port, pin) != GPIO_PIN_RESET)
  {
    return 0;                       /* 没按下 */
  }
  HAL_Delay(20);                    /* 消抖窗口 */
  return (HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_RESET) ? 1 : 0;
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  printf("\r\n==== RM2027 HW4 : TIM2_CH1 PWM + SG90 + OLED ====\r\n");

  OLED_Init(0);         /* PB8=SCL，PB9=SDA，软件 I²C，SSD1306 序列 */

  Servo_Init();         /* 先把 CCR 写成 1500，再启动 PWM：上电即中位 */

  /* 上电先摆一帧 90°，确认“屏亮 + 串口通”两件事都成立，再开始跑序列 */
  g_angle = 90.0f;
  Servo_SetAngle(g_angle);
  ShowAll(g_angle);
  HAL_Delay(500);

  /* ---- 必做：定角序列 0° -> 45° -> 90° -> 135° -> 180°，每点停 1 秒 ----
   * 用 HAL_Delay 是可以的：这一阶段没有别的任务在等。
   * 代价是这 5 秒里按键完全不响应——这正是第 3 课的“阻塞 vs 非阻塞”。 */
  {
    static const float seq[5] = {0.0f, 45.0f, 90.0f, 135.0f, 180.0f};
    for (uint8_t i = 0; i < 5; i++)
    {
      g_angle = seq[i];
      Servo_SetAngle(g_angle);
      ShowAll(g_angle);
      HAL_Delay(1000);
    }
  }

  /* 序列结束停在 180°，这里退回 90°，给按键留出加减的空间 */
  g_angle = 90.0f;
  Servo_SetAngle(g_angle);
  ShowAll(g_angle);
  HAL_Delay(300);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    /* ---- 进阶 A：PA1 每次 +15°，PA2 每次 -15°，范围 0°~180° ---- */
    uint8_t k1 = Key_Confirm(GPIOA, GPIO_PIN_1);
    uint8_t k2 = Key_Confirm(GPIOA, GPIO_PIN_2);

    if (k1 && !k1_prev)                /* 只认“刚按下”这一下，按住不放不连发 */
    {
      g_angle += 15.0f;
      if (g_angle > 180.0f) g_angle = 180.0f;
      Servo_SetAngle(g_angle);         /* 按下即动，不等松开 */
      ShowAll(g_angle);
    }

    if (k2 && !k2_prev)
    {
      g_angle -= 15.0f;
      if (g_angle < 0.0f) g_angle = 0.0f;
      Servo_SetAngle(g_angle);
      ShowAll(g_angle);
    }

    k1_prev = k1;
    k2_prev = k2;
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 71;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 19999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */
  HAL_TIM_MspPostInit(&htim2);

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pins : PA1 PA2 */
  GPIO_InitStruct.Pin = GPIO_PIN_1|GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
