# platform-windows

<p align="left">
  <a href="https://github.com/mrXena/platform-windows/stargazers"><img src="https://img.shields.io/github/stars/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Stars" alt="GitHub stars"></a>
  <a href="https://github.com/mrXena/platform-windows/network/members"><img src="https://img.shields.io/github/forks/mrXena/platform-windows?style=flat-square&logo=github&label=GitHub%20Forks" alt="GitHub forks"></a>
  <a href="https://github.com/mrXena/platform-windows/actions/workflows/ci.yml"><img src="https://github.com/mrXena/platform-windows/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-Apache--2.0-blue?style=flat-square" alt="License"></a>
  <img src="https://img.shields.io/badge/Language-C11-00599C?style=flat-square" alt="C11">
  <img src="https://img.shields.io/badge/Python-3.11+-3776AB?style=flat-square&logo=python&logoColor=white" alt="Python 3.11+">
</p>

[简体中文](README.md) | English

The `win` package runs [mrX](https://github.com/mrXena/mrX) applications and driver tests on Windows. Inject input, inspect output and simulate faults using memory, files or TCP.

[Quick start](#quick-start) · [Local checks](#local-checks-and-ci) · [Documentation](#documentation)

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
├── include/platform/    Kconfig, mr_platform.h, mr_win_sim.h
├── platform/port/       clock, IRQ, diagnostics
├── platform/irq/        deferred IRQ worker
├── platform/drivers/    ADC, CAN, Flash, GPIO, I2C, SPI, UART
├── tests/sim_test.c     win_sim
├── ci/run.py            Win64, Win32, sanitizers
└── package.toml         win
```

## Quick start

Use Git and Python 3.11+ in the mrX `develop` root. Replace `main` with a tested commit ID for reproducible builds.

```bash
python -m pip install -r scripts/requirements.txt
python scripts package install https://github.com/mrXena/platform-windows.git --ref main
python scripts package status win --check
python scripts kconfig
```

Use a MinGW-w64 toolchain and remove any previous platform before installation. Compile the installed `platform/` sources with mrX. Link `-lws2_32` if `MR_USE_WIN_UART_TCP` is enabled. The offline guide is at `platform/README.md`.

## Simulated devices

| Backend | Typical test |
|---|---|
| UART | Use stdio for a console, TCP for a terminal or memory buffers for protocol tests. |
| Flash | Model NOR erase and program rules in a file. Inject a partial operation to test restart behavior. |
| GPIO / ADC | Change pin levels and sample values or step an ADC stream. |
| CAN | Apply filters, inject frames, inspect the TX queue or select loopback. Enable CAN FD separately. |
| SPI / I2C | Attach a callback or a simulated EEPROM to a chip select or address. |

## First test: an in-memory UART

Enable `MR_USE_DRIVER_UART` and save this as `board.hts`. Memory mode needs no TCP listener.

```dts
/dts-v1/;
/ {
    console {
        compatible = "win,uart";
        win,mode = <2>;
    };
};
```

Run `python scripts htc -i board.hts --require-binding --strict-bindings` and rebuild. After `mr_user_init()`, find `console`, set up the device and use `mr_sim_uart_rx_push()` and `mr_sim_uart_tx_pop()` to exercise the application. Release the reference when finished.

## Troubleshooting

Check Winsock linkage for unresolved TCP symbols. Assign each Flash test its own `win,path` to avoid sharing persistent state. Windows scheduling affects latency; validate real-time behavior and electrical characteristics on the target board.

## Local checks and CI

Use Windows and MinGW-w64 GCC. The `win_sim` suite covers all seven backends. Win64 also tests CAN FD; Win32 and sanitizer jobs exercise Classic CAN.

Run from this repository with the mrX `develop` checkout at `../mrX` and the required toolchain on PATH:

```bash
python -m pip install -r ../mrX/scripts/requirements.txt
python ci/run.py --list
python ci/run.py --mrx ../mrX --job win64
```

## Documentation

- [Test sources](tests/sim_test.c) · [Package guide (Chinese)](README.md)
- [mrX · Integration](https://github.com/mrXena/mrX/blob/develop/document/usage.md) · [Packages](https://github.com/mrXena/mrX/blob/develop/document/scripts/package/package.md) · [Framework tests](https://github.com/mrXena/mrX/blob/develop/document/test/test.md)
- [Test matrix and tools](ci/README.md) · [GitHub Actions](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml)

## License

[Apache-2.0](LICENSE)
