# platform-windows CI

[![CI](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml/badge.svg)](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml)

`tests/sim_test.c` 的 `win_sim` 套件覆盖 GPIO、ADC、Flash、UART、CAN、I²C 和 SPI。
Win64 默认配置额外验证 CAN FD；Win32 和 Sanitizer 配置使用 Classic CAN。

## 选择验证目标

| 任务 | 入口 | 检查重点 |
|---|---|---|
| `win64` | [仿真套件](../tests/sim_test.c) | 七类后端及 CAN FD |
| `win32` | [平台接口](../include/platform/mr_win_sim.h) | 32 位构建和 Classic CAN |
| `win64-sanitizers` | [后端实现](../platform/drivers/) | ASan / UBSan 下运行仿真测试 |

复现问题时先记录目标位宽、启用的驱动开关和失败用例。文件模拟 Flash 时，为不同测试分配独立路径；TCP 测试先确认监听端口可用。

## 本地运行

从本仓库根目录执行，默认使用相邻的 `../mrX`，可用 `--mrx` 指定其他检出目录。
需要 Python 3.11+、Git、框架 `scripts/requirements.txt` 和对应的编译器。
测试读取本仓库的工作树，在独立框架快照中安装和构建，包含未提交的改动。

```bash
python ci/run.py --list
python ci/run.py --mrx ../mrX --job win64 --dry-run
python ci/run.py --mrx ../mrX --job win64
python ci/run.py
```

## GitHub Actions

PR：`win64`。推送、手动和每日任务：`win64, win32, win64-sanitizers`。
定时使用 mrX `develop`，其他运行使用组织设定的框架版本。组织变量 `MRX_CI_REF` 应设置为包含 `ci/integration/run.py` 的 mrX 完整提交 SHA；
未设置时使用工作流固定的 [`4c4ca0c`](https://github.com/mrXena/mrX/commit/4c4ca0cd2b9dea7d80bcafb8da9dbd8ad7fb531a)。工具链和缓存见 [mrX CI](https://github.com/mrXena/mrX/blob/develop/ci/README.md)。

## 排查失败

1. 先用 `--list` 确认任务名，再通过 `--dry-run` 核对框架路径和将要执行的命令。
2. 复现远程失败时，使用日志中的框架提交、工具链版本和同一任务。工作树包含本地修改，必要时同时核对两个仓库的 `git status`。
3. 如果只有每日检查失败，比较该次运行与普通推送使用的依赖版本。保留首条编译或测试错误及其上下文。

返回[仓库首页](../README.md)。
