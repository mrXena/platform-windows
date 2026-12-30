# platform-windows

<p align="left">
  <a href="https://github.com/mrXena/platform-windows/stargazers"><img src="https://img.shields.io/github/stars/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Stars" alt="GitHub stars"></a>
  <a href="https://github.com/mrXena/platform-windows/network/members"><img src="https://img.shields.io/github/forks/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Forks" alt="GitHub forks"></a>
  <a href="https://github.com/mrXena/platform-windows/actions/workflows/ci.yml"><img src="https://github.com/mrXena/platform-windows/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-Apache--2.0-blue?style=flat-square" alt="License"></a>
  <img src="https://img.shields.io/badge/Language-C11-00599C?style=flat-square" alt="Language">
  <img src="https://img.shields.io/badge/Python-3.11+-3776AB?style=flat-square&logo=python&logoColor=white" alt="Python">
</p>

[简体中文](README.md) | English

The [mrX](https://github.com/mrXena/mrX) host simulation package `win` for
Windows. Run applications and driver tests on a PC, inject input and inspect
output through memory, files or TCP, and reproduce device faults.

[Capabilities](#capabilities) · [Quick start](#quick-start) · [Peripheral guide](#peripheral-guide) · [Troubleshooting](#troubleshooting) · [Local checks and CI](#local-checks-and-ci)

## Architecture

```text
Application -> mrX device APIs -> win,* backends <- mr_sim_* test helpers
                                      |
                     memory queues / files / Winsock
mrX kernel -> mr_port_* -> Windows timers and worker threads
```

## Repository layout

```text
platform-windows/
├── include/platform/  # Kconfig, mr_platform.h, mr_win_sim.h
├── platform/port/     # clock, IRQ and diagnostics
├── platform/irq/      # deferred IRQ worker thread
├── platform/drivers/  # ADC, CAN, Flash, GPIO, I2C, SPI, UART
├── documents/         # Documentation index
├── tests/sim_test.c   # win_sim
├── ci/run.py          # Win64, Win32, sanitizers
└── package.toml       # win
```

## Capabilities

| Area                          | Windows                                                                        |
|-------------------------------|--------------------------------------------------------------------------------|
| [UART](#uart)                 | Standard input/output, TCP terminal, in-memory ring buffers                    |
| [Flash](#flash)               | File-backed persistence, erase/program rules and partial-write fault injection |
| [GPIO and ADC](#gpio-and-adc) | Simulated pin levels and sample values                                         |
| [CAN](#can)                   | Inject frames, inspect the TX queue, test filters and loopback                 |
| [SPI and I2C](#spi-and-i2c)   | Test slave devices through callbacks or simulated EEPROMs                      |

## Quick start

### 1. Install the port

Prepare Python 3.11+, Git and MinGW-w64 GCC. The Windows atomic operations use
`_Static_assert`. Enable C11 or use a compiler that supports it in C99 mode.
Run in the mrX `develop` root. Each project uses one platform; uninstall the
previous platform before switching.

```bash
python -m pip install -r scripts/requirements.txt
python scripts package install https://github.com/mrXena/platform-windows.git --ref main
python scripts package status win --check
python scripts kconfig
```

The offline guide is at `platform/README.md`. For reproducible builds, merge
this entry into `packages.toml`, replace `main` with a tested commit ID and run
`python scripts package sync`.

```toml
[packages]
"win" = { git = "https://github.com/mrXena/platform-windows.git", ref = "main" }
```

If this repository is checked out in a sibling directory, replace the install
command above with `python scripts package install ../platform-windows`.

### 2. Configure the board and assign resources

Simulation drivers are instantiated automatically through the `compatible`
string in a HardTree (`.hts`) file, or created directly in C tests through the
`mr_sim_*` API provided by `<mrX/platform/mr_platform.h>` to inject input and
inspect state.

#### Configuration options

| Kconfig                       | Description                                                                                                |
|-------------------------------|------------------------------------------------------------------------------------------------------------|
| `MR_USE_WIN`                  | Always enabled                                                                                             |
| `MR_USE_WIN_IRQ_DEFER_HOOK`   | Deferred IRQ execution driven by a host thread (requires `MR_USE_IRQ_DEFER`)                               |
| `MR_USE_WIN_UART_TCP`         | Winsock2 TCP listener backend for UART (depends on `MR_USE_DRIVER_UART`, default `y`; MinGW must link `-lws2_32`) |
| `MR_CFG_WIN_UART_RX_BUF_SIZE` | Per-instance RX ring buffer size in bytes, default 4096; the memory-mode TX ring buffer uses the same size |

1. `MR_USE_WIN_IRQ_DEFER_HOOK` and `MR_USE_WIN_UART_TCP` both default to
   enabled; turn them off as needed in Kconfig and size
   `MR_CFG_WIN_UART_RX_BUF_SIZE` for the instance count and frame lengths.
   `MR_USE_WIN` is always enabled.
2. Compile the framework together with the installed `platform/` sources; see
   the [mrX integration guide](https://github.com/mrXena/mrX/blob/develop/documents/usage.md).
   With MinGW / GCC and `MR_USE_WIN_UART_TCP` enabled, add `-lws2_32` to the
   link options.
3. A host thread advances the low-resolution clock at `MR_CFG_TICK_PER_SECOND`,
   waiting for the next tick with a Windows waitable timer. With
   `MR_USE_CLOCK_HIRES` enabled, the high-resolution clock seeds its base from
   Unix time and accumulates elapsed time through `QueryPerformanceCounter`.
   Diagnostics and assertions write to `stdout`; a failed assertion flushes the
   output and ends the process. With `MR_USE_TRACE` enabled, the default
   `mr_port_trace()` discards received trace events.

### 3. Describe peripherals and build

Enable `MR_USE_DRIVER_UART` and save the following as `board.hts`. Memory mode
occupies no TCP port and suits automated protocol tests.

```dts
/dts-v1/;
/ {
    console {
        compatible = "win,uart";
        win,mode = <2>;
    };
};
```

Run `python scripts htc -i board.hts --require-binding --strict-bindings` and
rebuild. After the framework starts, find `console` and call
`mr_driver_setup()`. Inject input from the test side with
`mr_sim_uart_rx_push()` and inspect bytes emitted by the application with
`mr_sim_uart_tx_pop()`. Release the driver reference when finished.

## Peripheral guide

The sections below list the working modes, HardTree properties and test
interfaces of each simulated peripheral.

[UART](#uart) · [Flash](#flash) · [GPIO and ADC](#gpio-and-adc) · [CAN](#can) · [SPI and I2C](#spi-and-i2c)

### UART

`win,uart` supports three working modes:

- **Stdio mode (default, `MR_SIM_UART_MODE_STDIO`)**: `write` goes to `stdout`
  and flushes immediately; a background thread reads `stdin` into the receive
  ring
  buffer without blocking and reports `MR_UART_WAIT_RX_READY`.
- **TCP listener mode (`MR_SIM_UART_MODE_TCP`)**: listens on `host:port`
  (default `127.0.0.1`) so terminal tools connect directly; after a disconnect
  the
  listener accepts the next connection; `port = 0` lets the system assign a
  temporary port, query it through `mr_sim_uart_tcp_port()`.
- **Memory buffer mode (`MR_SIM_UART_MODE_MEM`)**: pure in-memory TX/RX ring
  buffers; combine `mr_sim_uart_rx_push()` / `mr_sim_uart_tx_pop()` to verify
  protocol stacks without blocking in unit tests.

A TX stream reports completion only after it is written in full. In memory mode,
a request larger than the TX ring buffer returns
`-MR_ERANGE` and a request with insufficient free space returns `-MR_EAGAIN`; in
both cases nothing is enqueued.
When stdio or TCP produces a short write, the TX stream returns `-MR_EIO`; query
the backend-reported written byte count with
`mr_uart_tx_stream_offset()`.

HardTree properties (all optional):

| Property   | Default       | Description                                               |
|------------|---------------|-----------------------------------------------------------|
| `win,port` | `0`           | Non-zero switches to TCP listener mode and binds the port |
| `win,host` | `"127.0.0.1"` | TCP listen address                                        |
| `win,mode` | Auto          | Explicit mode (`0`=stdio, `1`=tcp, `2`=mem)               |

The following node selects TCP mode explicitly and lets the system assign the
listening port.

```dts
uart_sim: uart-sim {
    compatible = "win,uart";
    status = "okay";
    win,mode = <1>;
    win,port = <0>;
};
```

### Flash

`win,flash` models a NOR flash persisted in a host file:

- **Real erase/program rules**: new or enlarged files are filled with
  `erased_byte` (default `0xFF`); `erase`
  enforces `erase_size` alignment; `program` enforces `program_size` alignment
  without implicit erase — in the
  erased `0xFF` state only `1 -> 0` bit flips are allowed, and with
  `strict = MR_TRUE` illegal `0 -> 1`
  programming returns `-MR_EIO`.
- **Power-loss injection**: `mr_sim_flash_power_loss_arm()` skips `op_countdown`
  writes/erases,
  then processes only the first `partial_bytes` bytes of the next operation.
  When triggered it releases the simulator lock and calls the optional callback;
  when the callback returns or none is registered, the operation returns
  `-MR_EIO`.

HardTree properties (all optional):

| Property           | Default           | Description                                  |
|--------------------|-------------------|----------------------------------------------|
| `win,path`         | `"win_flash.bin"` | Host file path                               |
| `win,size`         | 256 KiB           | Modeled capacity                             |
| `win,erase_size`   | 4096              | Erase granularity (bytes)                    |
| `win,program_size` | 4                 | Program granularity (bytes)                  |
| `win,page_size`    | 256               | Reported page size (bytes)                   |
| `win,erased_byte`  | `0xFF`            | Erased value                                 |
| `win,strict`       | `MR_TRUE`         | Reject writes that violate the program rules |

### GPIO and ADC

`win,gpio` and `win,adc` are backed by in-memory state tables and expose test
helpers:

- **GPIO**: `mr_sim_gpio_init()`, `mr_sim_gpio_set()`, `mr_sim_gpio_get()`,
  `mr_sim_gpio_port_set()`, `mr_sim_gpio_port_get()`. Changing an input level
  with `mr_sim_gpio_set()`
  triggers `MR_GPIO_WAIT_EXTI` events according to the pin's
  `MR_GPIO_MODE_IRQ_*` configuration.
- **ADC**: `mr_sim_adc_init()`, `mr_sim_adc_set()`, `mr_sim_adc_get()`,
  `mr_sim_adc_set_millivolt()`; with `MR_USE_DRIVER_ADC_STREAM` enabled,
  `mr_sim_adc_stream_step()`
  also steps stream sampling and triggers `HALF`/`FULL` events.

### CAN

Controllers created by `win,can` or `mr_sim_can_init()` start in the stopped
state. Call `mr_can_configure()`
with a non-zero bitrate to enable them. Add filters with `mr_can_filter_add()`
before receiving, attach waiters
with `mr_can_event_attach()`, and enable the events with
`mr_can_event_enable()`.

- **Normal mode**: `mr_sim_can_rx_push()` injects a frame and returns `1` when
  enqueued, `0` when filtered.
  `mr_sim_can_tx_pop()` dequeues a submitted frame in order and completes the
  send; an empty queue returns `0`.
- **Silent mode**: injecting receive frames is allowed; transmissions return
  `-MR_EPERM`.
- **Internal loopback**: transmissions pass the receive filters and complete
  immediately,
  without calling `mr_sim_can_tx_pop()`.
- **External loopback**: `mr_sim_can_tx_pop()` feeds the dequeued frame into the
  receive filters.

TX and RX queues hold 16 frames each; filters have 16 slots. A full TX queue
returns `-MR_EAGAIN`;
a full RX queue drops the new frame and reports `MR_CAN_WAIT_RX_OVERFLOW` as
needed. On cancel, stop or driver deletion,
controllers with `MR_CAN_WAIT_TX_ERROR` enabled return the `marker` of each
aborted frame one by one.
Tests should serialize configuration, stopping, frame injection and dequeuing.

With `MR_USE_DRIVER_CAN_FD` enabled, set `fd = 1` to exchange CAN-FD frames;
using BRS also requires
a non-zero `data_bitrate`.

### SPI and I2C

`win,spi` and `win,i2c` provide virtual host buses. Test code attaches device
callbacks to a chip select or address,
while the application keeps using the standard `mr_spi_*` / `mr_i2c_*` APIs:

- **I2C**: `mr_sim_i2c_attach()` / `mr_sim_i2c_detach()`, plus a ready-made fake
  EEPROM
  `mr_sim_i2c_eeprom_attach()` (1/2-byte addressing, write and repeated-START
  random reads; unattached addresses return
  `-MR_ENOENT` to model NACK).
- **SPI**: `mr_sim_spi_attach()` / `mr_sim_spi_detach()`, plus a ready-made fake
  EEPROM
  `mr_sim_spi_eeprom_attach()` (WREN/WRDI/RDSR/READ/WRITE instructions; an
  unattached chip select
  returns `0xFF` on MISO).

## Troubleshooting

- Undefined Winsock symbols: check the TCP switch and the `-lws2_32` link
  option.
- Stale data when rerunning Flash tests: the simulated file keeps its content.
  Isolate each test instance's `win,path` and define the initial state of every
  test explicitly.
- Host thread scheduling affects latency; protocol features can be regressed
  here, while electrical characteristics and real-time behavior must be
  validated on the target board.
- Run `python scripts package uninstall win` before switching platforms, and
  update the project dependency list.

## Local checks and CI

Use Windows and MinGW-w64 GCC. The `win_sim` suite covers the seven simulated
peripherals. The default Win64 job also validates CAN FD; Win32 and sanitizer
configurations validate Classic CAN.

Run from this repository with the mrX `develop` checkout at `../mrX` and the
required toolchain on PATH:

```bash
python -m pip install -r ../mrX/scripts/requirements.txt
python ci/run.py --list
python ci/run.py --mrx ../mrX --job win64
```

## Documentation

- [Package and documentation index](documents/README.md)
- [Kconfig](https://github.com/mrXena/platform-windows/blob/main/include/platform/Kconfig) · [package.toml](https://github.com/mrXena/platform-windows/blob/main/package.toml) · [Test sources](https://github.com/mrXena/platform-windows/blob/main/tests/sim_test.c)
- [mrX · Integration](https://github.com/mrXena/mrX/blob/develop/documents/usage.md) · [Packages](https://github.com/mrXena/mrX/blob/develop/documents/scripts/package/package.md) · [Framework tests](https://github.com/mrXena/mrX/blob/develop/documents/tests/test.md)
- [Test matrix and tools](https://github.com/mrXena/platform-windows/blob/main/ci/README.md) · [GitHub Actions](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml)

## License

[Apache-2.0](LICENSE)
