# platform-windows 文档

在 Windows 上运行应用时，可通过仿真接口注入 GPIO、ADC、串口、CAN 和总线数据。

## 从哪里开始

| 任务 | 阅读入口 |
|:---|:---|
| 安装 Windows 平台并运行第一个仿真串口示例 | [核心特性](../README.md#核心特性) · [快速开始](../README.md#快速开始) |
| 查看各仿真外设模式、属性与 `mr_sim_*` 接口 | [仿真外设参考](../README.md#仿真外设参考) · [常见问题](../README.md#常见问题) |
| 复现 `win64` 验证任务 | [测试矩阵](https://github.com/mrXena/platform-windows/blob/main/ci/README.md#测试矩阵) · [本地运行](https://github.com/mrXena/platform-windows/blob/main/ci/README.md#本地运行指南) |

## 包与接入指南

| 包名 | 包目录 | 安装后的说明 |
|:---|:---|:---|
| [win](../README.md) | `.` | `platform/README.md` |

## 安装与验证

在 `mrX/` 根目录执行。示例使用 `main`，可复现构建请替换为完整提交 SHA。

```bash
python scripts package install https://github.com/mrXena/platform-windows.git --ref main
python scripts package status win --check
```

从源码仓库运行测试参见 [CI 说明](https://github.com/mrXena/platform-windows/blob/main/ci/README.md)。更多命令见 [mrX 包管理](https://github.com/mrXena/mrX/blob/develop/documents/scripts/package/package.md)。
