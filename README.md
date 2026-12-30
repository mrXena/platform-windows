# platform-windows

<p align="left">
  <a href="https://github.com/mrXena/platform-windows/stargazers"><img src="https://img.shields.io/github/stars/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Stars" alt="GitHub stars"></a>
  <a href="https://github.com/mrXena/platform-windows/network/members"><img src="https://img.shields.io/github/forks/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Forks" alt="GitHub forks"></a>
  <a href="https://github.com/mrXena/platform-windows/actions/workflows/ci.yml"><img src="https://github.com/mrXena/platform-windows/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-Apache--2.0-blue?style=flat-square" alt="License"></a>
  <img src="https://img.shields.io/badge/Language-C11-00599C?style=flat-square" alt="Language">
  <img src="https://img.shields.io/badge/Python-3.11+-3776AB?style=flat-square&logo=python&logoColor=white" alt="Python">
</p>

简体中文 | [English](README_en.md)

面向 Windows 的 [mrX](https://github.com/mrXena/mrX) 主机仿真包 `win`。在 PC 上运行应用和驱动测试，通过内存、文件或 TCP 注入输入、检查输出，复现设备异常。

[支持范围](#支持范围) · [快速开始](#快速开始) · [外设指南](#外设指南) · [常见问题](#常见问题) · [本地验证与持续集成](#本地验证与持续集成)

## 架构概览

```text
Application -> mrX device APIs -> win,* backends <- mr_sim_* test helpers
                                      |
                     memory queues / files / Winsock
mrX kernel -> mr_port_* -> Windows timers and worker threads
```

## 目录结构

```text
platform-windows/
├── include/platform/  # Kconfig, mr_platform.h, mr_win_sim.h
├── platform/port/     # 时钟、中断与诊断
├── platform/irq/      # 延迟中断工作线程
├── platform/drivers/  # ADC, CAN, Flash, GPIO, I2C, SPI, UART
├── documents/         # 文档目录
├── tests/sim_test.c   # win_sim
├── ci/run.py          # Win64, Win32, sanitizers
└── package.toml       # win
```

## 支持范围

| 模块                        | Windows                                |
|-----------------------------|----------------------------------------|
| [UART](#uart)               | 标准输入输出、TCP 终端、内存环形缓冲区 |
| [Flash](#flash)             | 文件持久化、擦写约束与部分写入故障注入 |
| [GPIO 与 ADC](#gpio-与-adc) | 模拟引脚电平和采样值                   |
| [CAN](#can)                 | 注入帧、检查发送队列、测试过滤和回环   |
| [SPI 与 I2C](#spi-与-i2c)   | 通过回调或模拟 EEPROM 测试从设备       |

## 快速开始

### 1. 安装平台包

准备 Python 3.11+、Git 和 MinGW-w64 GCC。Windows 原子操作使用 `_Static_assert`，请启用 C11，或确认编译器在 C99 模式下支持该扩展。在 mrX `develop` 根目录执行。一个工程只能安装一个平台，切换前先卸载原平台。

```bash
python -m pip install -r scripts/requirements.txt
python scripts package install https://github.com/mrXena/platform-windows.git --ref main
python scripts package status win --check
python scripts kconfig
```

安装后可离线查阅 `platform/README.md`。团队工程可将以下依赖合并到 `packages.toml`，用已验证的提交 ID 替换 `main`，再执行 `python scripts package sync`。

```toml
[packages]
"win" = { git = "https://github.com/mrXena/platform-windows.git", ref = "main" }
```

如果已在相邻目录检出本仓库，可将上面的安装命令替换为 `python scripts package install ../platform-windows`。

### 2. 配置工程与资源归属

#### 配置项

外设仿真驱动可通过 HardTree（`.hts`）的 `compatible` 自动实例化，也可以通过 `<mrX/platform/mr_platform.h>` 提供的 `mr_sim_*` 接口在 C 测试中直接创建、注入输入和检查状态。

| Kconfig                       | 说明                                                                              |
|-------------------------------|-----------------------------------------------------------------------------------|
| `MR_USE_WIN`                  | 固定启用                                                                          |
| `MR_USE_WIN_IRQ_DEFER_HOOK`   | 启用宿主线程驱动的延迟中断执行（依赖 `MR_USE_IRQ_DEFER`）                         |
| `MR_USE_WIN_UART_TCP`         | 启用 UART 的 Winsock2 TCP 监听后端（依赖 `MR_USE_DRIVER_UART`，默认 `y`，MinGW 需链接 `-lws2_32`） |
| `MR_CFG_WIN_UART_RX_BUF_SIZE` | 每实例 RX 环形缓冲区大小（字节），默认 4096；内存模式的 TX 环形缓冲区使用相同大小 |

1. `MR_USE_WIN_IRQ_DEFER_HOOK` 与 `MR_USE_WIN_UART_TCP` 默认启用，在 Kconfig 中按需关闭，并按实例数量与帧长调整 `MR_CFG_WIN_UART_RX_BUF_SIZE`。`MR_USE_WIN` 固定启用。
2. 将框架源码和安装后的 `platform/` 纳入构建，具体步骤见 [mrX 接入指南](https://github.com/mrXena/mrX/blob/develop/documents/usage.md)。使用 MinGW / GCC 且启用 `MR_USE_WIN_UART_TCP` 时，在链接参数中加入 `-lws2_32`。
3. 低分辨率时钟由宿主线程按 `MR_CFG_TICK_PER_SECOND` 推进，使用 Windows 可等待计时器等待下一节拍。启用 `MR_USE_CLOCK_HIRES` 时，高分辨率时钟用 Unix 时间建立初值，再通过 `QueryPerformanceCounter` 累计经过时间。诊断和断言输出到 `stdout`，断言失败时刷新输出并结束进程。启用 `MR_USE_TRACE` 时，默认 `mr_port_trace()` 丢弃收到的跟踪事件。

### 3. 描述外设并构建

启用 `MR_USE_DRIVER_UART`，将以下内容保存为 `board.hts`。内存模式不占用 TCP 端口，适合自动化协议测试。

```dts
/dts-v1/;
/ {
    console {
        compatible = "win,uart";
        win,mode = <2>;
    };
};
```

运行 `python scripts htc -i board.hts --require-binding --strict-bindings` 并重新构建。启动框架后查找 `console` 并执行 `mr_driver_setup()`。测试端使用 `mr_sim_uart_rx_push()` 注入输入，用 `mr_sim_uart_tx_pop()` 检查应用发出的字节。结束后归还驱动引用。

## 外设指南

以下各节列出每个仿真外设的工作模式、HardTree 属性和测试接口。

[UART](#uart) · [Flash](#flash) · [GPIO 与 ADC](#gpio-与-adc) · [CAN](#can) · [SPI 与 I2C](#spi-与-i2c)

### UART

`win,uart` 支持三种工作模式：

- **Stdio 模式（默认，`MR_SIM_UART_MODE_STDIO`）**：`write` 输出到 `stdout` 并立即刷新，后台线程非阻塞读取 `stdin` 到接收环形缓冲并上报 `MR_UART_WAIT_RX_READY`。
- **TCP 监听模式（`MR_SIM_UART_MODE_TCP`）**：自动监听 `host:port`（默认 `127.0.0.1`），接受调试终端等主机工具直连，断线后自动接受下一次重连；`port = 0` 时由系统分配临时端口，可通过 `mr_sim_uart_tcp_port()` 查询。
- **内存缓冲模式（`MR_SIM_UART_MODE_MEM`）**：纯内存收发环形缓冲，配合 `mr_sim_uart_rx_push()` / `mr_sim_uart_tx_pop()` 在单元测试中无阻塞验证协议栈。

TX stream 完整写入后才上报完成。内存模式下，请求超过发送环形缓冲容量时返回 `-MR_ERANGE`，当前可用空间不足时返回 `-MR_EAGAIN`，这两种情况下均不入队。Stdio 或 TCP 返回短写时，TX stream 返回 `-MR_EIO`，可通过 `mr_uart_tx_stream_offset()` 查询后端报告的已写入字节数。

HardTree 属性（均可选）：

| 属性       | 默认值        | 说明                                        |
|------------|---------------|---------------------------------------------|
| `win,port` | `0`           | 非 0 时自动启用 TCP 监听模式并绑定该端口    |
| `win,host` | `"127.0.0.1"` | TCP 监听地址                                |
| `win,mode` | 自动推导      | 显式指定模式（`0`=stdio，`1`=tcp，`2`=mem） |

以下节点显式选择 TCP 模式，由系统分配监听端口。

```dts
uart_sim: uart-sim {
    compatible = "win,uart";
    status = "okay";
    win,mode = <1>;
    win,port = <0>;
};
```

### Flash

`win,flash` 使用宿主文件持久化模拟 NOR Flash：

- **真实擦写规则**：新建或扩容文件自动以 `erased_byte`（默认 `0xFF`）填充；`erase` 强制 `erase_size` 对齐；`program` 强制 `program_size` 对齐且不隐式擦除——`0xFF` 擦除态下只允许 `1 -> 0` 位翻转，`strict = MR_TRUE` 时非法 `0 -> 1` 编程返回 `-MR_EIO`。
- **掉电注入**：`mr_sim_flash_power_loss_arm()` 跳过 `op_countdown` 次写/擦除，随后在下一次操作中仅尝试处理前 `partial_bytes` 字节。触发后释放模拟器锁，再调用可选回调；如果回调返回或未注册回调，操作返回 `-MR_EIO`。

HardTree 属性（均可选）：

| 属性               | 默认值            | 说明                   |
|--------------------|-------------------|------------------------|
| `win,path`         | `"win_flash.bin"` | 宿主文件路径           |
| `win,size`         | 256 KiB           | 模拟容量               |
| `win,erase_size`   | 4096              | 擦除粒度（字节）       |
| `win,program_size` | 4                 | 编程粒度（字节）       |
| `win,page_size`    | 256               | 报告的页大小（字节）   |
| `win,erased_byte`  | `0xFF`            | 擦除值                 |
| `win,strict`       | `MR_TRUE`         | 拒绝违反编程规则的写入 |

### GPIO 与 ADC

`win,gpio` 和 `win,adc` 均基于内存状态表实现，并开放测试辅助函数：

- **GPIO**：`mr_sim_gpio_init()`、`mr_sim_gpio_set()`、`mr_sim_gpio_get()`、`mr_sim_gpio_port_set()`、`mr_sim_gpio_port_get()`。调用 `mr_sim_gpio_set()` 改变输入电平时，会自动按引脚配置的 `MR_GPIO_MODE_IRQ_*` 条件触发 `MR_GPIO_WAIT_EXTI` 事件。
- **ADC**：`mr_sim_adc_init()`、`mr_sim_adc_set()`、`mr_sim_adc_get()`、`mr_sim_adc_set_millivolt()`，启用 `MR_USE_DRIVER_ADC_STREAM` 时还提供 `mr_sim_adc_stream_step()` 用于步进流采样并触发 `HALF`/`FULL` 事件。

### CAN

`win,can` 和 `mr_sim_can_init()` 创建的控制器初始为停机状态。调用 `mr_can_configure()` 设置非零波特率后启用。接收前用 `mr_can_filter_add()` 添加过滤器，订阅通知时用 `mr_can_event_attach()` 挂接等待者，并用 `mr_can_event_enable()` 开启对应事件。

- **正常模式**：`mr_sim_can_rx_push()` 注入一帧，入队返回 `1`，被过滤返回 `0`。`mr_sim_can_tx_pop()` 按提交顺序取出一帧并完成发送，空队列返回 `0`。
- **静默模式**：允许注入接收帧，发送返回 `-MR_EPERM`。
- **内部回环**：发送时立即经过接收过滤器并完成发送，无需调用 `mr_sim_can_tx_pop()`。
- **外部回环**：调用 `mr_sim_can_tx_pop()` 时将取出的帧送入接收过滤器。

收发队列各容纳 16 帧，过滤器有 16 个槽位。发送队列满时返回 `-MR_EAGAIN`；接收队列满时丢弃新帧并按需上报 `MR_CAN_WAIT_RX_OVERFLOW`。取消、停机或删除驱动时，已开启 `MR_CAN_WAIT_TX_ERROR` 的控制器逐帧回传被中止帧的 `marker`。测试应将配置和停机与帧注入、取出操作串行化。

启用 `MR_USE_DRIVER_CAN_FD` 后，设置 `fd = 1` 可收发 CAN-FD 帧，使用 BRS 时还需配置非零 `data_bitrate`。

### SPI 与 I2C

`win,spi` 和 `win,i2c` 提供虚拟主机总线。测试代码可以把器件回调挂到指定片选或地址，应用侧仍通过标准 `mr_spi_*` / `mr_i2c_*` API 访问：

- **I2C**：`mr_sim_i2c_attach()` / `mr_sim_i2c_detach()`，内置即用型假 EEPROM `mr_sim_i2c_eeprom_attach()`（支持 1/2 字节地址、写与 repeated-START 随机读，未挂载地址返回 `-MR_ENOENT` 模拟 NACK）。
- **SPI**：`mr_sim_spi_attach()` / `mr_sim_spi_detach()`，内置即用型假 EEPROM `mr_sim_spi_eeprom_attach()`（支持 WREN/WRDI/RDSR/READ/WRITE 指令，未挂载片选 MISO 返回 `0xFF`）。

## 常见问题

- Winsock 符号未定义：检查 TCP 开关和 `-lws2_32` 链接参数。
- 重跑 Flash 测试时读到旧数据：模拟文件会保留内容。隔离测试实例的 `win,path`，明确每次测试的初始状态。
- 主机线程调度会影响延迟，协议功能可在这里回归，电气特性和实时性需在目标板验证。
- 切换平台前执行 `python scripts package uninstall win`，并同步更新工程的依赖声明。

## 本地验证与持续集成

使用 Windows 和 MinGW-w64 GCC。`win_sim` 覆盖七类仿真外设。Win64 默认任务还验证 CAN FD，Win32 和 Sanitizer 配置验证 Classic CAN。

在本仓库根目录执行。假设已将 mrX 的 `develop` 分支检出到相邻的 `../mrX`，并安装所需工具链：

```bash
python -m pip install -r ../mrX/scripts/requirements.txt
python ci/run.py --list
python ci/run.py --mrx ../mrX --job win64
```

## 文档导航

- [包与接入文档](documents/README.md)
- [Kconfig](https://github.com/mrXena/platform-windows/blob/main/include/platform/Kconfig) · [package.toml](https://github.com/mrXena/platform-windows/blob/main/package.toml) · [测试源码](https://github.com/mrXena/platform-windows/blob/main/tests/sim_test.c)
- [mrX · 工程接入](https://github.com/mrXena/mrX/blob/develop/documents/usage.md) · [包管理](https://github.com/mrXena/mrX/blob/develop/documents/scripts/package/package.md) · [框架测试](https://github.com/mrXena/mrX/blob/develop/documents/tests/test.md)
- [测试矩阵与工具链](https://github.com/mrXena/platform-windows/blob/main/ci/README.md) · [GitHub Actions](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml)

## 许可证

[Apache-2.0](LICENSE)
