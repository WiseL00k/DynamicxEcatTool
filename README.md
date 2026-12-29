# DynamicxEcatTool

DynamicxEcatTool 是一款 EtherCAT 上位机调试工具，用于台架联调、从站配置和通信诊断。界面使用 Qt 6 / QML，C++ 后端通过 SOEM 管理总线，并使用 YAML 加载设备配置。

## 主要功能

| 功能 | 能做什么 |
| --- | --- |
| [测试与烧录](docs/usage.md#测试与烧录) | 检查周期通信和工作计数器，烧录 EEPROM HEX 或通过 FoE 下载固件 BIN |
| [总线配置](docs/usage.md#总线配置) | 用 ESI 匹配在线从站，查看 AL 状态、PDO 映射和 CoE 对象字典，读写 SDO |
| [DC 同步测试](docs/usage.md#dc-同步测试) | 设定 SYNC0 周期与偏移，查看从站回读、主机周期和超期统计 |
| [ECAT2CANFD](docs/usage.md#ecat2canfd) | 配置多从站双 CAN 通道，发送和查看 CAN 报文，监视双向 PDO |
| [达妙电机 MIT 调试](docs/usage.md#达妙电机-mit-调试) | 通过 MIT 从站或 ECAT2CANFD 调试达妙电机 |
| [设备调试](docs/usage.md#设备调试) | 从 YAML 加载设备配置并查看电机和 IMU 在线状态 |
| [IMU 从站](docs/usage.md#imu-从站) | 采集 MPU6050 温度、加速度与角速度，可配置量程并比较四种姿态来源 |

## 快速开始

1. Windows x64 使用安装器，EtherCAT 通信需要启用 WinPcap API 兼容模式的 Npcap。Ubuntu 20.04 / 24.04 LTS 选对应的 amd64 AppImage 或 deb，网卡通信需要 root 或相应的 raw socket 权限。[安装包下载与部署](packaging/README.md)
2. 打开应用，在顶部选择与从站直连的网卡，再进入左侧功能页面。[使用指南](docs/usage.md)
3. 需要从源码运行时，查看依赖、CMake 命令和自动测试入口。[开发与测试](docs/development.md)

## 仓库结构

| 路径 | 内容 |
| --- | --- |
| [App/](App/) · [qml/](qml/) · [icons/](icons/) | 应用启动、QML 页面与界面资源 |
| [Backend/](Backend/) | 总线会话、设备配置、烧录及各功能的控制逻辑 |
| [SOEM/](SOEM/) · [SOEM_interface/](SOEM_interface/) | SOEM 子模块及主站封装 |
| [config/](config/) | ESI、示例 YAML、EEPROM 与固件文件 |
| [cmake/](cmake/) · [test/](test/) | 构建辅助、自动测试及实机探针 |
| [docs/](docs/) · [packaging/](packaging/) | 使用文档、固件升级说明和安装包构建 |
| [agent/](agent/) | AI 开发资料和历史归档 |

自 v0.4.0 版本引入AI辅助开发
