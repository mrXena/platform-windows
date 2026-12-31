# platform-windows

<p align="left">
  <a href="https://github.com/mrXena/platform-windows/stargazers"><img src="https://img.shields.io/github/stars/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Stars" alt="GitHub stars"></a>
  <a href="https://github.com/mrXena/platform-windows/network/members"><img src="https://img.shields.io/github/forks/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Forks" alt="GitHub forks"></a>
  <a href="https://github.com/mrXena/platform-windows/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/mrXena/platform-windows/ci.yml?branch=main&style=flat-square&label=CI" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-Apache--2.0-blue?style=flat-square" alt="License"></a>
  <img src="https://img.shields.io/badge/Language-C11-00599C?style=flat-square" alt="Language">
  <img src="https://img.shields.io/badge/Python-3.11+-3776AB?style=flat-square&logo=python&logoColor=white" alt="Python">
</p>

[简体中文](README.md) | English

**platform-windows** is the Windows host simulation platform package (`win`) for [mrX](https://github.com/mrXena/mrX). It lets you run mrX applications and driver tests on a PC, injecting inputs and inspecting outputs over memory buffers, files, or TCP ports.

## Architecture Overview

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

## Key Features

- **Hardware-Free PC Simulation**: Run kernel services, libc, VFS, drivers, and unit tests directly on Windows without a target board.
- **7 Simulated Peripherals**: Built-in [UART](#uart), [Flash](#flash), [GPIO & ADC](#gpio--adc), [CAN](#can), and [SPI & I2C](#spi--i2c) backends, instantiated via HardTree or controlled directly through `mr_sim_*` helpers.
- **Fault & Error Injection**: Supports NOR Flash erase/program rules with partial power-loss injection, CAN filtering/loopback/silent modes, and virtual I2C/SPI EEPROM slaves.
- **Host Clocks & Deferred IRQs**: Low-resolution ticks use a Windows waitable timer thread; `MR_USE_CLOCK_HIRES` uses `QueryPerformanceCounter`; deferred IRQs run on a host worker thread.

## Directory Structure

```text
platform-windows/
├── include/platform/  # Kconfig, mr_platform.h, mr_win_sim.h
├── platform/port/     # Clocks, IRQs, and diagnostic output
├── platform/irq/      # Deferred IRQ worker thread
├── platform/drivers/  # ADC, CAN, Flash, GPIO, I2C, SPI, UART sim backends
├── documents/         # Documentation index
├── tests/sim_test.c   # Simulated peripheral unit tests (win_sim)
├── ci/run.py          # Win64 / Win32 / Sanitizer verification runner
└── package.toml       # Install manifest (package win)
```

## Quick Start

- **Prerequisites**: Python 3.11+, Git, and MinGW-w64 GCC (atomic helpers use `_Static_assert`, so C11 is recommended).
- **Working directory**: Run steps 1–4 from the **`mrX/` root directory**. Only one platform package can be installed per project; uninstall the previous one before switching (`python scripts package uninstall <old-pkg>`).

### 1. Install Host Tool Dependencies

```bash
python -m pip install -r scripts/requirements.txt
```

### 2. Install the Windows Platform Package

```bash
python scripts package install https://github.com/mrXena/platform-windows.git --ref main
```

> If you already checked out this repository next to `mrX`, install locally with `python scripts package install ../platform-windows`.
> For reproducible team projects, declare it in `packages.toml` (replace `main` with a verified commit SHA) and run `python scripts package sync`:
>
> ```toml
> [packages]
> "win" = { git = "https://github.com/mrXena/platform-windows.git", ref = "main" }
> ```

### 3. Configure Kconfig

```bash
python scripts kconfig
```

Review these key options (defaults work out of the box for most simulations):

| Option | Default | Description |
|:---|:---|:---|
| `MR_USE_WIN` | Always on | Windows platform master switch |
| `MR_USE_WIN_IRQ_DEFER_HOOK` | On | Host worker thread for deferred IRQs (requires `MR_USE_IRQ_DEFER`) |
| `MR_USE_WIN_UART_TCP` | On | Enable Winsock2 TCP backend for UART (requires `MR_USE_DRIVER_UART`; link `-lws2_32`) |
| `MR_CFG_WIN_UART_RX_BUF_SIZE` | `4096` | Per-instance RX ring buffer size in bytes (also used for TX in memory mode) |

### 4. Describe Simulated Peripherals and Generate Headers

Enable `MR_USE_DRIVER_UART` and save a minimal `board.hts` (memory mode opens no TCP ports and suits automated tests):

```dts
/dts-v1/;
/ {
    console {
        /* Bind Windows simulated UART */
        compatible = "win,uart";
        /* Operating mode: 0=stdio, 1=tcp, 2=memory buffer */
        win,mode = <2>;
    };
};
```

Compile the hardware tree to generate `mr_hardgen.h`:

```bash
python scripts htc -i board.hts --require-binding --strict-bindings
```

### 5. Add to Your Build

- **CMake**: Call `add_subdirectory(<mrX> ...)` and link `mrX::mrx`.
- **MinGW / GCC linker flag**: Add `-lws2_32` when `MR_USE_WIN_UART_TCP` is enabled.

### 6. Use a Simulated Peripheral in C

Initialize the framework with `mr_user_init()`, look up `console`, and inject/read bytes via `mr_sim_uart_*`:

```c
#include <mrX.h>
#include <mrX/drivers/uart/mr_uart.h>
#include <mrX/platform/mr_win_sim.h>

int main(void) {
    mr_uint8_t rx_buf[16];
    mr_ssize_t n;
    mr_driver_t *uart;

    /* 1. Initialize mrX and registered simulated peripherals */
    mr_user_init();

    /* 2. Find and set up the UART by its HardTree node name */
    uart = mr_driver_find("console");
    if (uart != MR_NULL && mr_driver_setup(uart) == 0) {
        /* 3. Inject RX bytes from the test side */
        mr_sim_uart_rx_push(uart, (const mr_uint8_t *)"hello", 5);

        /* 4. Read them via the standard UART API */
        n = mr_uart_read(uart, rx_buf, sizeof(rx_buf));
        (void)n;

        /* 5. Release the driver reference when done */
        mr_driver_put(uart);
    }
    return 0;
}
```

## Simulated Peripheral Reference

### UART

`win,uart` supports three modes:

- **Stdio (default, `MR_SIM_UART_MODE_STDIO`)**: Writes flush directly to `stdout`; a background thread reads `stdin` into the RX ring buffer and signals `MR_UART_WAIT_RX_READY`.
- **TCP listener (`MR_SIM_UART_MODE_TCP`)**: Listens on `host:port` (default `127.0.0.1`), accepts host terminal connections, and re-accepts after disconnect; `port = 0` allocates an ephemeral port queryable via `mr_sim_uart_tcp_port()`.
- **Memory buffer (`MR_SIM_UART_MODE_MEM`)**: Pure in-memory ring buffers paired with `mr_sim_uart_rx_push()` / `mr_sim_uart_tx_pop()` for non-blocking protocol tests.

TX stream reports completion only after all bytes are written. In memory mode, requests larger than the TX buffer return `-MR_ERANGE`, and insufficient free space returns `-MR_EAGAIN` without enqueueing. Short writes on Stdio or TCP return `-MR_EIO`; query bytes written via `mr_uart_tx_stream_offset()`.

| HardTree Property | Default | Description |
|:---|:---|:---|
| `win,port` | `0` | Non-zero selects TCP listener mode and binds this port |
| `win,host` | `"127.0.0.1"` | TCP bind address |
| `win,mode` | Auto | Explicit mode (`0`=stdio, `1`=tcp, `2`=mem) |

### Flash

`win,flash` persists simulated NOR Flash in a host file:

- **Realistic erase/program rules**: New or grown files fill with `erased_byte` (default `0xFF`). `erase` enforces `erase_size` alignment; `program` enforces `program_size` alignment without implicit erase (`strict = MR_TRUE` rejects illegal `0 -> 1` writes with `-MR_EIO`).
- **Power-loss injection**: `mr_sim_flash_power_loss_arm()` skips `op_countdown` operations, then processes only `partial_bytes`, releases the lock, invokes an optional callback, and returns `-MR_EIO`.

| HardTree Property | Default | Description |
|:---|:---|:---|
| `win,path` | `"win_flash.bin"` | Host file path |
| `win,size` | `256 KiB` | Simulated capacity |
| `win,erase_size` | `4096` | Erase granularity (bytes) |
| `win,program_size` | `4` | Program granularity (bytes) |
| `win,page_size` | `256` | Reported page size (bytes) |
| `win,erased_byte` | `0xFF` | Erased byte value |
| `win,strict` | `MR_TRUE` | Reject writes violating NOR program rules |

### GPIO & ADC

- **GPIO**: `mr_sim_gpio_init()`, `mr_sim_gpio_set()`, `mr_sim_gpio_get()`, `mr_sim_gpio_port_set()`, `mr_sim_gpio_port_get()`. Input level changes trigger `MR_GPIO_WAIT_EXTI` according to the pin's `MR_GPIO_MODE_IRQ_*` configuration.
- **ADC**: `mr_sim_adc_init()`, `mr_sim_adc_set()`, `mr_sim_adc_get()`, `mr_sim_adc_set_millivolt()`; with `MR_USE_DRIVER_ADC_STREAM`, `mr_sim_adc_stream_step()` advances streaming capture.

### CAN

Controllers start stopped and are enabled by calling `mr_can_configure()` with a non-zero bitrate. RX and TX queues hold 16 frames each; filters have 16 slots.

- **Normal mode**: `mr_sim_can_rx_push()` injects a frame (`1` queued, `0` filtered); `mr_sim_can_tx_pop()` pops and completes a TX frame (`0` if empty).
- **Silent mode**: Allows RX injection; TX returns `-MR_EPERM`.
- **Internal / External loopback**: Internal loopback delivers TX directly to RX filters; external loopback feeds the frame back on `mr_sim_can_tx_pop()`.
- **CAN-FD**: Enable `MR_USE_DRIVER_CAN_FD` and set `fd = 1`; BRS requires a non-zero `data_bitrate`.

### SPI & I2C

- **I2C**: `mr_sim_i2c_attach()` / `mr_sim_i2c_detach()`, plus built-in EEPROM `mr_sim_i2c_eeprom_attach()` (1/2-byte address, writes, repeated-START reads; unattached addresses return `-MR_ENOENT`).
- **SPI**: `mr_sim_spi_attach()` / `mr_sim_spi_detach()`, plus built-in EEPROM `mr_sim_spi_eeprom_attach()` (WREN/WRDI/RDSR/READ/WRITE; unattached CS returns `0xFF`).

## Troubleshooting

- **Undefined Winsock symbols**: Link `-lws2_32` when `MR_USE_WIN_UART_TCP` is enabled.
- **Stale Flash data across test runs**: Backing files persist between runs; use separate `win,path` values per test.
- **Timing differences**: Host thread scheduling affects latency; verify electrical behavior and real-time timing on hardware.
- **Switching platforms**: Run `python scripts package uninstall win` first and update `packages.toml`.

## Local Verification & CI

Run from this repository root with `mrX` checked out at `../mrX` and MinGW-w64 GCC installed:

```bash
python -m pip install -r ../mrX/scripts/requirements.txt
python ci/run.py --list
python ci/run.py --mrx ../mrX --job win64
```

## Documentation Navigation

| Category | Documents | Description |
|:---|:---|:---|
| **Platform Docs** | [Docs Index](documents/README.md) · [Kconfig](https://github.com/mrXena/platform-windows/blob/main/include/platform/Kconfig) · [package.toml](https://github.com/mrXena/platform-windows/blob/main/package.toml) | Documentation index, options, and install mapping |
| **Simulated Peripherals** | [UART](#uart) · [Flash](#flash) · [GPIO & ADC](#gpio--adc) · [CAN](#can) · [SPI & I2C](#spi--i2c) | Operating modes, properties, and helper APIs |
| **Test Reference** | [sim_test.c](https://github.com/mrXena/platform-windows/blob/main/tests/sim_test.c) | Unit tests covering all 7 simulated peripherals |
| **mrX Framework** | [Usage Guide](https://github.com/mrXena/mrX/blob/develop/documents/usage.md) · [Package Management](https://github.com/mrXena/mrX/blob/develop/documents/scripts/package/package.md) · [Test Framework](https://github.com/mrXena/mrX/blob/develop/documents/tests/test.md) | General integration, package commands, and tests |
| **Verification & CI** | [CI Matrix & Toolchains](https://github.com/mrXena/platform-windows/blob/main/ci/README.md) · [GitHub Actions](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml) | Win64 / Win32 / Sanitizer verification and CI status |

## License

This project is licensed under the [Apache-2.0](LICENSE) License.
