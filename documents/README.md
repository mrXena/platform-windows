# platform-windows 文档

在 Windows 上运行应用时，可通过模拟接口注入 GPIO、ADC、串口和总线数据。

## 包与接入指南

| 包名 | 包目录 | 安装后的说明 |
|---|---|---|
| [win](../README.md) | `.` | `platform/README.md` |

## 安装与验证

在 mrX 根目录执行。示例使用 `main`，可复现构建请将它替换为完整提交 SHA。

```bash
python scripts package install https://github.com/mrXena/platform-windows.git --ref main
python scripts package status win --check
```

从源码仓库运行测试，参见 [CI 说明](https://github.com/mrXena/platform-windows/blob/main/ci/README.md)。更多命令见 [mrX 包管理](https://github.com/mrXena/mrX/blob/develop/documents/scripts/package/package.md)。
