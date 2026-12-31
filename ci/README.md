# platform-windows 本地验证与持续集成

[![CI](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/mrXena/platform-windows/actions/workflows/ci.yml)

`tests/sim_test.c` 的 `win_sim` 套件覆盖 GPIO、ADC、Flash、UART、CAN、I²C 和 SPI。Win64 默认配置额外验证 CAN FD；Win32 和 Sanitizer 配置使用 Classic CAN。

## 目录结构

- [ci/run.py](run.py)：将当前工作树传给 [mrX 集成测试入口](https://github.com/mrXena/mrX/blob/develop/ci/integration/run.py)。
- [Windows 仿真用例](../tests/sim_test.c)
- [CI 工作流](../.github/workflows/ci.yml)：选择运行环境、触发条件与测试任务。

## GitHub Actions 流水线

| 触发条件 | 任务 |
|---|---|
| 目标分支为 `main`、`develop` 的 PR | `win64` |
| 推送到 `main`、`develop`，或手动运行 | `win64`、`win32`、`win64-sanitizers` |
| 每日 UTC 01:23 | 完整矩阵 |

任务在 `windows-2025` 上检出 mrX `develop`，通过 [setup-ci-python](https://github.com/mrXena/mrX/blob/develop/.github/actions/setup-ci-python/action.yml) 安装框架指定的 Python 和依赖。当前仓库检出到 `out/package/`，工作流从框架根目录调用 `python out/package/ci/run.py --mrx . --job win64`（以 `win64` 为例）。

复现时按检出日志中的 SHA 准备框架，用 `--mrx` 指向该目录。工具链和缓存见 [mrX CI](https://github.com/mrXena/mrX/blob/develop/ci/README.md)。

## 测试矩阵

| 任务               | 入口                                         | 检查重点                    |
|--------------------|----------------------------------------------|-----------------------------|
| `win64`            | [仿真套件](../tests/sim_test.c)              | 七类后端及 CAN FD           |
| `win32`            | [平台接口](../include/platform/mr_win_sim.h) | 32 位构建和 Classic CAN     |
| `win64-sanitizers` | [后端实现](../platform/drivers/)             | ASan / UBSan 下运行仿真测试 |

复现问题时先记录目标位宽、启用的驱动开关和失败用例。文件模拟 Flash 时，为不同测试分配独立路径；TCP 测试先确认监听端口可用。

## 本地运行指南

从本仓库根目录执行，默认使用相邻的 `../mrX`，可用 `--mrx` 指定其他检出目录。需要 Python 3.11+、Git、框架 `scripts/requirements.txt` 和对应的编译器。测试读取本仓库的工作树，在独立框架快照中安装和构建，包含未提交的改动。

```bash
python -m pip install -r ../mrX/scripts/requirements.txt
python ci/run.py --list
python ci/run.py --check
python ci/run.py --mrx ../mrX --job win64 --dry-run
python ci/run.py --mrx ../mrX --job win64
python ci/run.py
```

## 排查失败

1. 先用 `--list` 确认任务名，再通过 `--dry-run` 核对框架路径和将要执行的命令。
2. 复现远程失败时，使用日志中的框架提交、工具链版本和同一任务。工作树包含本地修改，必要时同时核对两个仓库的 `git status`。
3. 如果只有每日检查失败，比较该次运行与普通推送使用的依赖版本。保留首条编译或测试错误及其上下文。

返回[文档目录](../documents/README.md) · [仓库首页](../README.md)。
