# platform-windows

<p align="left">
  <a href="https://github.com/mrXena/platform-windows/stargazers"><img src="https://img.shields.io/github/stars/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Stars" alt="GitHub stars"></a>
  <a href="https://github.com/mrXena/platform-windows/network/members"><img src="https://img.shields.io/github/forks/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Forks" alt="GitHub forks"></a>
  <a href="https://github.com/mrXena/platform-windows/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/mrXena/platform-windows/ci.yml?branch=main&style=flat-square&label=CI" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-Apache--2.0-blue?style=flat-square" alt="License"></a>
  <img src="https://img.shields.io/badge/Language-C11-00599C?style=flat-square" alt="Language">
  <img src="https://img.shields.io/badge/Python-3.11+-3776AB?style=flat-square&logo=python&logoColor=white" alt="Python">
</p>

简体中文 | [English](README_en.md)

**platform-windows** 是面向 Windows 主机的 [mrX](https://github.com/mrXena/mrX) 仿真平台包（包名 `win`）。它让你在 PC 上直接运行 mrX 应用和驱动测试，通过内存缓冲、本地文件或 TCP 端口注入激励并验证行为。

## 架构概览

```text
  +-------------------------------------------------------------------+
  |         Your Application / Unit Tests (mr_sim_* test helpers)     |
  +---------------------------------+---------------------------------+
                                    | Call API / mr_user_init()
                                    v
  +-------------------------------------------------------------------+
  |                      mrX Framework Core                           |
  |              kernel / libc / drivers / fs / components            |
  +---------------------------------+---------------------------------+
                                    | mr_port_* & driver ops
                                    v
  +-------------------------------------------------------------------+
  |              platform-windows (installed to platform/)            |
  |  +--------------------------+----------------------------------+  |
  |  | port/ & irq/             | drivers/                         |  |
  |  | Waitable timer / QPC /   | UART / Flash / GPIO / ADC / CAN  |  |
  |  | defer worker thread      | SPI / I2C (sim backends)         |  |
  |  +--------------------------+----------------------------------+  |
  +---------------------------------+---------------------------------+
                                    |
                                    v
  +-------------------------------------------------------------------+
  |              Windows OS (memory queues / files / Winsock2)        |
  +-------------------------------------------------------------------+
```

## 核心特性

- **PC 端无硬件仿真**：在 Windows 上直接运行内核、C 库、文件系统、驱动框架与单元测试，无需连接开发板。
- **7 类仿真外设**：内置 [UART](#uart)、[Flash](#flash)、[GPIO 与 ADC](#gpio-与-adc)、[CAN](#can)、[SPI 与 I2C](#spi-与-i2c) 仿真后端，既可通过 HardTree 自动实例化，也可通过 `mr_sim_*` 接口在 C 测试中直接控制。
- **故障与异常注入**：支持 Flash 擦写约束检查与掉电部分写入模拟、CAN 过滤/回环/静默模式、I2C/SPI 虚拟 EEPROM 从设备。
- **主机端时钟与中断**：低分辨率节拍由 Windows 可等待计时器线程驱动；启用 `MR_USE_CLOCK_HIRES` 后使用 `QueryPerformanceCounter` 计时；延迟中断由宿主工作线程执行。

## 目录结构

```text
platform-windows/
├── include/platform/  # Kconfig、mr_platform.h、mr_win_sim.h
├── platform/port/     # 时钟、中断与诊断输出
├── platform/irq/      # 延迟中断工作线程
├── platform/drivers/  # ADC、CAN、Flash、GPIO、I2C、SPI、UART 仿真驱动
├── documents/         # 仓库文档入口
├── tests/sim_test.c   # 仿真外设单元测试（win_sim）
├── ci/run.py          # Win64 / Win32 / Sanitizer 验证入口
└── package.toml       # 安装清单（包名 win）
```

## 快速开始

- **前置条件**：Python 3.11+、Git、MinGW-w64 GCC（原子操作使用 `_Static_assert`，建议启用 C11）。
- **执行位置**：第 1～4 步在 **`mrX/` 根目录**执行；一个工程只能安装一个平台包，切换平台前先卸载原平台（`python scripts package uninstall <旧包名>`）。

### 1. 安装主机工具依赖

```bash
python -m pip install -r scripts/requirements.txt
```

### 2. 安装 Windows 平台包

```bash
python scripts package install https://github.com/mrXena/platform-windows.git --ref main
```

> 若已在相邻目录检出本仓库，可改为本地安装：`python scripts package install ../platform-windows`。
> 团队工程可将依赖写入 `packages.toml`（建议将 `main` 替换为已验证的提交 SHA），后续只需执行 `python scripts package sync`：
>
> ```toml
> [packages]
> "win" = { git = "https://github.com/mrXena/platform-windows.git", ref = "main" }
> ```

### 3. 配置 Kconfig

```bash
python scripts kconfig
```

按需确认以下配置项（默认已适配常见仿真场景）：

| 配置项 | 默认值 | 说明 |
|:---|:---|:---|
| `MR_USE_WIN` | 固定启用 | Windows 平台总开关 |
| `MR_USE_WIN_IRQ_DEFER_HOOK` | 启用 | 宿主线程驱动延迟中断（依赖 `MR_USE_IRQ_DEFER`） |
| `MR_USE_WIN_UART_TCP` | 启用 | 启用 UART Winsock2 TCP 后端（依赖 `MR_USE_DRIVER_UART`，MinGW 需链接 `-lws2_32`） |
| `MR_CFG_WIN_UART_RX_BUF_SIZE` | `4096` | 每实例 RX 环形缓冲大小（字节）；内存模式下 TX 缓冲同此大小 |

### 4. 描述仿真外设并生成头文件

启用 `MR_USE_DRIVER_UART`，创建最小 `board.hts`（内存模式不占用端口，适合自动化测试）：

```dts
/dts-v1/;
/ {
    console {
        /* 绑定 Windows 仿真串口 */
        compatible = "win,uart";
        /* 工作模式：0=stdio，1=tcp，2=纯内存缓冲 */
        win,mode = <2>;
    };
};
```

编译硬件树并生成 `mr_hardgen.h`：

```bash
python scripts htc -i board.hts --require-binding --strict-bindings
```

### 5. 纳入应用构建

- **CMake**：通过 `add_subdirectory(<mrX> ...)` 链接 `mrX::mrx`。
- **MinGW / GCC 链接参数**：启用 `MR_USE_WIN_UART_TCP` 时必须加上 `-lws2_32`。

### 6. 在应用中使用仿真外设

调用 `mr_user_init()` 初始化框架后，查找 `console` 并通过 `mr_sim_uart_*` 注入/读取数据：

```c
#include <mrX.h>
#include <mrX/drivers/uart/mr_uart.h>
#include <mrX/platform/mr_win_sim.h>

int main(void) {
    mr_uint8_t rx_buf[16];
    mr_ssize_t n;
    mr_driver_t *uart;

    /* 1. 初始化框架与已注册的仿真外设 */
    mr_user_init();

    /* 2. 按 HardTree 节点名查找并初始化串口 */
    uart = mr_driver_find("console");
    if (uart != MR_NULL && mr_driver_setup(uart) == 0) {
        /* 3. 测试端向接收缓冲注入数据 */
        mr_sim_uart_rx_push(uart, (const mr_uint8_t *)"hello", 5);

        /* 4. 应用端通过标准 UART API 读取 */
        n = mr_uart_read(uart, rx_buf, sizeof(rx_buf));
        (void)n;

        /* 5. 使用完毕后归还驱动引用 */
        mr_driver_put(uart);
    }
    return 0;
}
```

## 仿真外设参考

### UART

`win,uart` 支持三种工作模式：

- **Stdio 模式（默认，`MR_SIM_UART_MODE_STDIO`）**：`write` 输出到 `stdout` 并立即刷新，后台线程非阻塞读取 `stdin` 到接收环形缓冲并上报 `MR_UART_WAIT_RX_READY`。
- **TCP 监听模式（`MR_SIM_UART_MODE_TCP`）**：监听 `host:port`（默认 `127.0.0.1`），接受主机调试终端直连，断线后自动等待重连；`port = 0` 时由系统分配临时端口，可通过 `mr_sim_uart_tcp_port()` 查询。
- **内存缓冲模式（`MR_SIM_UART_MODE_MEM`）**：纯内存收发环形缓冲，配合 `mr_sim_uart_rx_push()` / `mr_sim_uart_tx_pop()` 在单元测试中无阻塞验证协议栈。

TX stream 完整写入后才上报完成。内存模式下，请求超过发送环形缓冲容量时返回 `-MR_ERANGE`，当前可用空间不足时返回 `-MR_EAGAIN`（均不入队）。Stdio 或 TCP 返回短写时返回 `-MR_EIO`，可通过 `mr_uart_tx_stream_offset()` 查询已写入字节数。

| HardTree 属性 | 默认值 | 说明 |
|:---|:---|:---|
| `win,port` | `0` | 非 0 时自动启用 TCP 监听模式并绑定该端口 |
| `win,host` | `"127.0.0.1"` | TCP 监听地址 |
| `win,mode` | 自动推导 | 显式指定模式（`0`=stdio，`1`=tcp，`2`=mem） |

### Flash

`win,flash` 使用宿主文件持久化模拟 NOR Flash：

- **真实擦写规则**：新建或扩容文件自动填充 `erased_byte`（默认 `0xFF`）；`erase` 强制 `erase_size` 对齐；`program` 强制 `program_size` 对齐且不隐式擦除（`strict = MR_TRUE` 时非法 `0 -> 1` 编程返回 `-MR_EIO`）。
- **掉电注入**：`mr_sim_flash_power_loss_arm()` 跳过 `op_countdown` 次写/擦除，随后仅处理前 `partial_bytes` 字节，释放锁后调用可选回调并返回 `-MR_EIO`。

| HardTree 属性 | 默认值 | 说明 |
|:---|:---|:---|
| `win,path` | `"win_flash.bin"` | 宿主文件路径 |
| `win,size` | `256 KiB` | 模拟容量 |
| `win,erase_size` | `4096` | 擦除粒度（字节） |
| `win,program_size` | `4` | 编程粒度（字节） |
| `win,page_size` | `256` | 报告的页大小（字节） |
| `win,erased_byte` | `0xFF` | 擦除值 |
| `win,strict` | `MR_TRUE` | 拒绝违反编程规则的写入 |

### GPIO 与 ADC

- **GPIO**：`mr_sim_gpio_init()`、`mr_sim_gpio_set()`、`mr_sim_gpio_get()`、`mr_sim_gpio_port_set()`、`mr_sim_gpio_port_get()`。改变输入电平时自动按 `MR_GPIO_MODE_IRQ_*` 条件触发 `MR_GPIO_WAIT_EXTI`。
- **ADC**：`mr_sim_adc_init()`、`mr_sim_adc_set()`、`mr_sim_adc_get()`、`mr_sim_adc_set_millivolt()`；启用 `MR_USE_DRIVER_ADC_STREAM` 时另提供 `mr_sim_adc_stream_step()`。

### CAN

控制器初始为停机状态，调用 `mr_can_configure()` 设置非零波特率后启用。收发队列各容纳 16 帧，过滤器有 16 个槽位。

- **正常模式**：`mr_sim_can_rx_push()` 注入接收帧（入队返回 `1`，被过滤返回 `0`）；`mr_sim_can_tx_pop()` 取出并完成发送（空队列返回 `0`）。
- **静默模式**：允许注入接收帧，发送返回 `-MR_EPERM`。
- **内部 / 外部回环**：内部回环发送时立即进入过滤器；外部回环在 `mr_sim_can_tx_pop()` 时回送至过滤器。
- **CAN-FD**：启用 `MR_USE_DRIVER_CAN_FD` 后设置 `fd = 1` 即可收发，使用 BRS 时需配置非零 `data_bitrate`。

### SPI 与 I2C

- **I2C**：`mr_sim_i2c_attach()` / `mr_sim_i2c_detach()`，内置假 EEPROM `mr_sim_i2c_eeprom_attach()`（支持 1/2 字节地址、写与 repeated-START 随机读，未挂载地址返回 `-MR_ENOENT`）。
- **SPI**：`mr_sim_spi_attach()` / `mr_sim_spi_detach()`，内置假 EEPROM `mr_sim_spi_eeprom_attach()`（支持 WREN/WRDI/RDSR/READ/WRITE 指令，未挂载片选 MISO 返回 `0xFF`）。

## 常见问题

- **Winsock 符号未定义**：确认启用 `MR_USE_WIN_UART_TCP` 时链接了 `-lws2_32`。
- **重跑 Flash 测试读到旧数据**：模拟文件会保留上次内容，请为不同用例隔离 `win,path`。
- **时序差异**：宿主线程调度会影响延迟，实时性与电气特性仍需在目标板验证。
- **切换平台失败**：先执行 `python scripts package uninstall win`，并同步更新 `packages.toml`。

## 本地验证与 CI

在本仓库根目录执行（需已将 `mrX` 检出到相邻的 `../mrX` 并安装 MinGW-w64 GCC）：

```bash
python -m pip install -r ../mrX/scripts/requirements.txt
python ci/run.py --list
python ci/run.py --mrx ../mrX --job win64
```

## 文档导航

| 分类 | 文档 | 说明 |
|:---|:---|:---|
| **平台文档** | [包文档入口](documents/README.md) · [Kconfig](https://github.com/mrXena/platform-windows/blob/main/include/platform/Kconfig) · [package.toml](https://github.com/mrXena/platform-windows/blob/main/package.toml) | 文档入口、配置项与安装文件映射 |
| **仿真外设** | [UART](#uart) · [Flash](#flash) · [GPIO 与 ADC](#gpio-与-adc) · [CAN](#can) · [SPI 与 I2C](#spi-与-i2c) | 各仿真外设工作模式、属性与辅助接口 |
| **测试参考** | [sim_test.c](https://github.com/mrXena/platform-windows/blob/main/tests/sim_test.c) | 覆盖 7 类仿真外设的单元测试示例 |
| **mrX 框架** | [工程接入](https://github.com/mrXena/mrX/blob/develop/documents/usage.md) · [包管理](https://github.com/mrXena/mrX/blob/develop/documents/scripts/package/package.md) · [测试框架](https://github.com/mrXena/mrX/blob/develop/documents/tests/test.md) | 通用接入流程、包命令与单元测试框架 |
| **验证与 CI** | [测试矩阵与工具链](https://github.com/mrXena/platform-windows/blob/main/ci/README.md) · [GitHub Actions](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml) | Win64 / Win32 / Sanitizer 验证与 CI 状态 |

## 许可证

本项目基于 [Apache-2.0](LICENSE) 许可证开源。
