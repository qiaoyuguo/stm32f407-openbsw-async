# STM32F407 OpenBSW async 示例

在启明 STM32F407ZGT6 开发板上使用 OpenBSW 的 FreeRTOS 异步适配器，把 LED、
串口、LCD 和触摸屏分别放在独立的异步任务中运行。任务之间只通过投递消息通信，
不直接访问对方的数据。本工程使用芯片复位后的 16 MHz HSI 时钟，不依赖外部晶振
或 HAL；TIM2 提供 1 MHz 的 32 位异步计时，SysTick 用于 FreeRTOS。

## 应用功能

启动流程（见 `app/main.cpp` 中的 `start_app`）：

1. `TASK_DISPLAY` 初始化 LCD（FSMC 并口）。LCD 面板 ID 通过串口输出，ILI9341
   应为 `0x93`。
2. UART5 启动，输出 `UART5 async ready`。
3. `TASK_LED` 每 50 ms 检查一次闪烁周期。
4. `TASK_TOUCH` 开始轮询触摸屏，串口输出 `[touch] tap the 3 squares to calibrate`，
   LCD 显示第一个校准点。

| 任务 | 作用 |
| --- | --- |
| `TASK_UART` | UART5 收发与回显，每 5 秒输出一次状态 |
| `TASK_TOUCH` | 每 20 ms 通过位模拟 SPI 读取 XPT2046，去抖后投递按下事件 |
| `TASK_LED` | 维护界面状态（周期、模式、计数），控制 LED，并投递串口和屏幕更新 |
| `TASK_DISPLAY` | 绘制校准点和主界面 |

**触摸校准**：依次点击屏幕上的三个方块（左上 (20,20)、右上 (220,20)、左下
(20,300)，单位为屏幕像素）。校准成功后串口输出 `[touch] calibrated` 并显示主界面；
若三点几乎共线，输出 `[touch] calibration degenerate, retry` 并重新校准。

**主界面操作**（校准后，屏幕坐标）：

| 区域 | 颜色 | 动作 | 串口输出 |
| --- | --- | --- | --- |
| x 10–114，y 100–144 | 绿色 Faster | 闪烁周期减 100 ms（最小 100 ms） | `[touch] faster period=XXXms` |
| x 125–229，y 100–144 | 红色 Slower | 闪烁周期加 100 ms（最大 2000 ms） | `[touch] slower period=XXXms` |
| x 10–114，y 155–199 | 蓝色 Mode | 切换单灯闪烁与 LED0/LED1 交替闪烁 | `[touch] mode=single` 或 `mode=alternate` |
| x 125–229，y 155–199 | 黄色 Message | 输出一条消息，计数加一 | `[touch] message: ...` |

按钮没有文字标签（工程中没有字库），用颜色和位置区分；被触摸的按钮会以白色
边框高亮。

**LED**：LED0（PE3）和 LED1（PE4）。默认周期为 500 ms。单灯模式下 LED0 亮、灭各
一个周期；交替模式下 LED0 与 LED1 轮流亮一个周期。PG9（LED2）目前未被使用。

**屏幕显示**：顶部为当前周期（ms，绿色），底部为触摸事件计数（白色），底部色条
蓝色表示交替模式、绿色表示单灯模式。

**异步观察点**：点击屏幕只在 `TASK_TOUCH` 和 `TASK_LED` 中处理，LED 闪烁和每 5 秒
的串口状态输出不会因此停止。LCD 刷新和串口输出由各自的任务异步完成。

## UART5 异步任务

## UART5 异步任务

使用 3.3 V USB 转串口连接：PC12（TX）接适配器 RX，PD2（RX）接适配器 TX，
并共地。串口终端设置为 **115200、8N1、无流控**，关闭本地回显。启动后输出
`UART5 async ready`，随后输入的字节由 UART 任务回显，每 5 秒输出：

```text
status rx_dropped=0 tx_dropped=0 uart_errors=0
```

串口接收和发送通过中断及固定大小的缓冲区进行；接收中断通知 UART 任务处理，
不会在中断里回显。接收、发送缓冲区分别为 128 和 256 字节；满时不会阻塞，
`rx_dropped` 和 `tx_dropped` 累计丢弃字节数。`uart_errors` 累计硬件接收错误
事件（含溢出）；状态输出本身也可能因发送缓冲区满而丢失，之后可查看累计值。
计数器在复位后清零。状态文字会与回显数据共用串口，因此此示例不适用于
需要透明二进制通道的场景。UART 任务优先级低于 LED 任务。

## 依赖

- Bazelisk 或 Bazel 8.6.0。
- ARM GNU 工具链，OpenBSW 的 Bazel 工具链目前要求安装在
  `/opt/arm-gnu-toolchain`，包含 `bin/arm-none-eabi-gcc`。
- 拉取代码时初始化固定版本的 OpenBSW 子模块：

  ```sh
  git submodule update --init --recursive
  ```

  首次构建还需要联网获取 Bazel 模块依赖；无需相邻的 `../openbsw` 目录。

## 构建

```sh
bazel build -c dbg //app:firmware.elf
```

输出位于工作区内的 `.build/` 目录，固件为 `.build/bin/app/firmware.elf`；可改用
`-c opt` 构建优化版本。`.bazelrc` 中的设置：

- `startup --output_user_root=.build/bazel`：Bazel 的输出目录（execroot、install
  base 等）放在 `.build/bazel`。
- `build --symlink_prefix=.build/`：`bazel-bin`、`bazel-out`、`bazel-testlogs`
  等链接改为 `.build/bin`、`.build/out`、`.build/testlogs`。

请在工作区根目录运行 `bazel`，相对路径按当前目录解析。`bazel clean` 会清除
`.build/bazel` 中的输出。可使用
`/opt/arm-gnu-toolchain/bin/arm-none-eabi-size .build/bin/app/firmware.elf`
检查大小。

在宿主机运行 UART 缓冲区测试：

```sh
bazel test --platforms=@local_config_platform//:host //app:uart_buffers_test
```

## VS Code

安装 Cortex-Debug 扩展（`marus25.cortex-debug`），并确保 OpenOCD 和 ARM GDB
安装路径与 `.vscode/launch.json` 一致。默认构建任务 `Compile Debug` 使用
Bazel Debug 模式，`Compile Release` 使用优化模式；`Clean` 执行 `bazel clean`
清除本工作区的 Bazel 构建输出。

连接板卡和 CMSIS-DAP 后，按 F5 启动调试。调试前会自动执行 `Compile Debug`，
然后通过 OpenOCD 烧录固件并运行到 `main`。`.build/bin` 指向最近一次构建的
输出，调试启动期间请勿并行切换构建模式。

## 烧录与验证

连接启明板的 SWD 和 CMSIS-DAP 探针，并确认板卡供电。以下命令会写入板上
Flash：

```sh
openocd -f interface/cmsis-dap.cfg -f target/stm32f4x.cfg \
  -c "program .build/bin/app/firmware.elf verify reset exit"
```

复位后观察 LED0（PE3）和 UART5 的启动信息。默认约每 500 ms 翻转一次，触摸屏
可修改周期和模式。该示例使用静态任务内存；FreeRTOS 断言或任务栈溢出时将关闭中断并停机，
可用调试器查看 `board_assert_failed`。硬件运行、时序、串口和 LED 极性，以及
触摸屏（XPT2046）、LCD（ILI9341）的初始化和坐标方向，仍需在实板确认。注意
PB2 同时作为触摸 MISO 与 BOOT1，使用触摸时需确认 BOOT1 跳线状态。
