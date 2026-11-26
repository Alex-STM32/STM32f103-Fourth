# RM-2027 电控培训 第四次作业 · PWM 驱动 SG90 定位

海南大学 南海鲨 RoboMaster 电控组 · 第四次培训综合作业（第 9 课）

- 姓名：白羽涵
- 学号：20263009177
- 主控：STM32F103C8T6（最小系统板）
- 工程：`RM2027_HW4`（STM32CubeMX 生成 + CLion/CMake + arm-none-eabi-gcc 10.3.1）

---

## 1. 任务

用 TIM2_CH1（PA0）输出 50Hz PWM 驱动 SG90（180° 型），按 `0° → 45° → 90° → 135° → 180°`
依次转动，每点停 1 秒；同时把 `目标角度 / CCR / 脉宽` 三行显示在 OLED 上，并通过
USART1 打印同样的内容。

进阶 A（选做）已做：PA1 每次 +15°、PA2 每次 −15°，范围限制在 0°~180°，OLED 与串口实时跟随。

---

## 2. 接线

| 信号 | 接到 | 说明 |
| --- | --- | --- |
| 舵机 橙线（信号） | PA0 | TIM2_CH1，50Hz PWM |
| 舵机 红线（VCC） | 独立 5V 电源正极 | **不从板子 5V 取电**（SG90 堵转近 700mA，会把单片机拖到复位） |
| 舵机 棕线（GND） | 独立 5V 电源负极 | **必须与板子 GND 相连**，否则 PA0 的信号对方看不懂 |
| OLED SCL | PB8 | 软件 I²C |
| OLED SDA | PB9 | 软件 I²C |
| OLED VCC / GND | 3.3V / GND | |
| CH340 TX | PA10 | 交叉接 |
| CH340 RX | PA9 | 交叉接 |
| CH340 GND | 板子 GND | 共地 |
| 按键 1 | PA1 ↔ GND | 上拉输入，按下为低，+15° |
| 按键 2 | PA2 ↔ GND | 上拉输入，按下为低，−15° |

---

## 3. 时钟与定时器：PSC / ARR 怎么来的

### 3.1 定时器时钟

TIM2 挂在 **APB1** 总线上。本工程 APB1 分频 = 2，APB1 时钟 = 36MHz。

但 STM32 有一条规则：**APB1 分频系数 ≠ 1 时，定时器的时钟会自动乘以 2**。
所以 TIM2 实际拿到的是：

\[
f_{TIM2} = 36\ \text{MHz} \times 2 = 72\ \text{MHz}
\]

这一步最容易错：直接用 36MHz 算，频率会差一倍。

### 3.2 先定“1 个计数 = 1µs”

舵机的 CCR 本质是“高电平持续多少个计数”。如果把计数周期调成 1µs，
那么 **CCR 的数值就直接等于脉宽的微秒数**，后面所有角度换算都变整数。

计数频率 1MHz，于是：

\[
PSC = \frac{72\ \text{MHz}}{1\ \text{MHz}} - 1 = 71
\]

### 3.3 再定周期

舵机只认 50Hz，周期 20ms = 20000µs：

\[
ARR = \frac{20000\ \mu s}{1\ \mu s} - 1 = 19999
\]

### 3.4 代回验算

\[
f = \frac{72\,000\,000}{(71+1)\times(19999+1)}
  = \frac{72\,000\,000}{72 \times 20\,000}
  = 50\ \text{Hz}
\]

对得上，写入 CubeMX：

| 参数 | 值 | 说明 |
| --- | --- | --- |
| Prescaler | 71 | 1 计数 = 1µs |
| Counter Period (ARR) | 19999 | 20ms 周期 |
| Pulse（初始 CCR） | 1500（代码里写） | `.ioc` 里保持默认 0；`Servo_Init()` 在 `HAL_TIM_PWM_Start()` 之前先把 CCR 写成 1500，从第一个周期起就是中位，等效且更可靠 |
| Auto-reload preload | Enable | ARR 走影子寄存器，改频率时下一周期才生效 |

---

## 4. 角度换算与两端限幅

名义值：`0° = 500µs`、`180° = 2500µs`，线性插值：

\[
CCR = 500 + \frac{angle}{180} \times 2000
\]

两端 **各留余量**，做了两层限幅（`Core/Src/servo.c` 的 `AngleToCCR`）：

1. 角度先收进 `2° ~ 178°`；
2. 算出的 CCR 再夹在 `550 ~ 2450` 之间。

为什么是这两个数：

- 真实 SG90 的行程普遍比标称窄一点，给到 500/2500 会“咔咔”顶机械限位、堵转发热，久了会烧；
- `550µs` 对应 4.5°、`2450µs` 对应 175.5°，对绝大多数 SG90 都不顶；
- 只收 2° 时算出来是 522µs，仍偏极端，所以第二层按 CCR 直接夹更稳。

实际落点：

| 目标角度 | 理论脉宽 | 实际写进 CCR | 说明 |
| --- | --- | --- | --- |
| 0° | 0.500ms | **550** | 被下限夹住 |
| 45° | 1.000ms | 1000 | |
| 90° | 1.500ms | 1500 | |
| 135° | 2.000ms | 2000 | |
| 180° | 2.500ms | **2450** | 被上限夹住 |

OLED 第 1 行显示的是**目标角度**（0°/180° 照样显示 000/180），
第 2、3 行显示的是**真正写进寄存器的值**，两者对上表一致——这也是评分时一眼能核对的地方。

---

## 5. 代码结构

| 文件 | 作用 |
| --- | --- |
| `Core/Src/main.c` | 主流程：上电中位 → 定角序列 → 按键微调；printf 重定向；三行显示函数 |
| `Core/Src/servo.c` / `Core/Inc/servo.h` | `AngleToCCR`（两层限幅）、`Servo_SetAngle`、`Servo_Init` |
| `Core/Src/oled.c` / `Core/Inc/oled.h` | SSD1306 软件 I²C 驱动（SCL=PB8，SDA=PB9），含 `OLED_ShowNum` |
| `Core/Inc/oledfont.h` | 8x16 ASCII 字模（0x20~0x7E） |
| `RM2027_HW4.ioc` | CubeMX 配置：72MHz、TIM2_CH1、USART1、PA1/PA2 上拉输入 |
| `tools/生成后修复.ps1` | 每次 CubeMX 重新 GENERATE 后跑一遍，修链接脚本和 CMake 源列表 |

关键设计说明：

- **屏幕刷新策略**：软件 I²C 全屏刷一次要几十毫秒，主循环里反复刷会明显闪。
  这里只在“角度变了”或“序列走到下一个点”时刷新一次，每行只覆盖自己那几个字符，固定位宽，不留残影。
- **printf 重定向**：本工程用 GCC + picolibc，`syscalls.c` 里的 `_write` 是弱符号且内部转调
  `__io_putchar`，所以 `_write` 和 `__io_putchar` 两个都实现，覆盖所有调用路径。
- **按键**：读到低电平后延时 20ms 再确认一次（消抖），确认通过立刻调用 `Servo_SetAngle`，
  不等松开；用“上一轮电平”做按下沿判断，按住不连发。
- **序列阶段的阻塞**：`HAL_Delay(1000)` 期间按键完全不响应。如果要求序列与按键同时工作，
  就得换成定时器/中断驱动的状态机，而不是 delay。

---

## 6. 运行现象

1. 上电：舵机停在 90° 中位，OLED 显示 `Target:090deg / CCR   :1500 / Pulse :1.500ms`；
2. 之后 5 秒内依次走到 0°、45°、90°、135°、180°，每点停 1 秒，屏与串口同步刷新；
3. 序列结束退回 90°，进入按键模式：PA1 每按一次 +15°，PA2 每按一次 −15°，到 0°/180° 停住。

串口输出（115200 8N1）：

```
Target= 90 deg  CCR=1500  Pulse=1.500ms
Target=  0 deg  CCR= 550  Pulse=0.550ms
Target= 45 deg  CCR=1000  Pulse=1.000ms
Target= 90 deg  CCR=1500  Pulse=1.500ms
Target=135 deg  CCR=2000  Pulse=2.000ms
Target=180 deg  CCR=2450  Pulse=2.450ms
```

实际串口助手截图：

![串口输出](docs/serial.png)

---

## 7. 编译与烧录

```powershell
# 1) 若刚从 CubeMX 重新 GENERATE 过，先修链接脚本和 CMake 源列表
pwsh -File tools\生成后修复.ps1

# 2) CLion 里点 Build（Ninja + build\Debug），或命令行：
#    cmake --preset Debug ; cmake --build build\Debug

# 3) 烧录（ST-LINK V2，SWD）
python -m pyocd flash -t stm32f103c8 build\Debug\RM2027_HW4.elf
```

本次构建实测（arm-none-eabi-gcc 10.3.1，Debug）：

```
Memory region         Used Size  Region Size  %age Used
             RAM:        1864 B        20 KB      9.10%
           FLASH:       18748 B        64 KB     28.61%
```

---

## 8. 遇到过的问题

| 现象 | 原因 | 解决 |
| --- | --- | --- |
| Build 报 `STM32F103XX_FLASH.ld:105: non constant or forward reference` | CubeMX 生成的链接脚本用了 GCC 11+ 才支持的 `(READONLY)` 关键字，本机是 GCC 10.3.1 | 删掉 5 处 `(READONLY)`；**每次重新 GENERATE 都会被写回来**，所以做成 `tools/生成后修复.ps1` |
| 新加的 `oled.c` / `servo.c` 没被编译，链接报 undefined | `cmake/stm32cubemx/CMakeLists.txt` 是显式源文件清单，不自动收集 | 同样由 `tools/生成后修复.ps1` 补上 |
