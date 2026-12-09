# DynamicxEcatTool

DynamicxEcatTool 是一个基于 **Qt6 + QML + C++** 的 EtherCAT 调试与测试工具，用于在上位机侧完成网卡扫描、从站连接、通信状态查看与参数配置等操作。项目使用 [SOEM](https://github.com/OpenEtherCATsociety/SOEM) 进行 EtherCAT 主站通信，并通过 `yaml-cpp` 解析设备与从站配置文件。

## 测试平台

- Windows 11
- Ubuntu 20.04

Ubuntu 安装包按 20.04 LTS、24.04 LTS 分别构建，提供 AppImage 和 deb。请下载与系统版本对应的包；24.04 包不声明兼容 20.04 / 22.04。下载入口与安装说明见 [打包说明](packaging/README.md)。

## 主要功能

- 网卡扫描与选择
- EtherCAT 从站连接/断开与状态显示
- 测试界面、调试界面、参数配置界面（QML）
- 基于 YAML 的设备/从站配置加载
- 电机在线状态与日志输出
- DC SYNC0 同步测试、从站配置回读及主机周期诊断
- ECAT2CANFD 多从站配置、CAN 单次/周期提交、接收记录与双向 PDO 监视

## 目录结构

- [旧版教程与截图](agent/archive/tutorial/)已归档，供开发时查阅。
- `App/`：应用启动逻辑，包括字体选择与 QML 上下文注册
- `Backend/`：后端业务逻辑；`Config` 负责配置解析，`Ethercat` 负责主站、从站与 SDO 控制，`Monitor` 负责在线状态监控，`Flash` 负责 EEPROM/固件烧录，`Models`、`Network`、`Commands` 分别提供数据模型、网卡服务与电机命令封装
- `SOEM_interface/`：对 SOEM 的主站总线、从站基类、错误处理与工具接口进行封装
- `sample_config/`：示例 YAML 配置文件
- `qml/Main.qml`：主窗口与页面入口
- `qml/pages/`：测试与烧录、设备调试、参数配置、总线配置页面
- `qml/components/`：通用控件、导航、网卡选择、日志与烧录进度组件
- `qml/dialogs/`：确认与错误对话框
- `qml/theme/`：设计样式参数与主题切换控件
- `qml/adapters/`：会话状态与日志的界面适配器
- `qml/panels/`：MIT 电机参数面板

## 依赖环境

### Windows 11（x64）

- Git 及仓库锁定的 `SOEM` 子模块
- CMake >= 3.28（`SOEM` 子模块要求）
- Visual Studio 2022 的 MSVC C/C++ 编译工具和 Windows SDK，支持 C++17
- Ninja 或 MSBuild
- Qt6 MSVC x64 开发库，包含 `Core`、`Quick`、`QuickControls2`；当前 Windows CI 使用 Qt 6.8.3
- `yaml-cpp` 开发库，编译器和架构需与 Qt、应用一致
- 运行依赖：Microsoft Visual C++ x64 运行库、启用 WinPcap API-compatible Mode 的 Npcap

### Ubuntu 20.04 及以上

- Git 及仓库锁定的 `SOEM` 子模块
- CMake >= 3.28（`SOEM` 子模块要求）
- 支持 C++17 的 GCC/G++ 编译工具
- Ninja 或 Make
- Qt6 开发库，包含 `Core`、`Quick`、`QuickControls2`
- `yaml-cpp` 开发库
- 系统提供的 POSIX 线程库与实时库（`pthread`、`rt`）

自动测试额外需要 Qt6 的 `Test` 和 `QuickTest` 模块。

## 运行

***运行软件前，***

***给软件提供管理员权限（windows平台）***

***需要Sudo运行（Ubuntu 平台）***

编译成功后运行生成的可执行文件（名称为 `DynamicxEcatTool`）。

主要功能页面如下：

### 1. 测试界面

- **网卡选择与连接控制**：支持刷新网卡列表、选择目标网卡、连接/停止 EtherCAT 测试流程，并通过状态灯显示当前连接状态。
- **运行日志查看**：实时显示后端输出日志，便于观察通信过程和错误信息。
- **EEPROM 烧录**：可选择从站地址与 `.hex` 文件，执行 EEPROM 烧录并查看进度与结果。

固件 FoE 失败时，日志、错误弹窗和任务结果保留阶段码（如 `FW010`）、SOEM 原始返回值、从站返回的 FoE 错误码，以及可回读的 AL 状态/错误码。`FirmwareTool::lastResult()` 提供对应结构化字段，关闭连接后仍可读取。

报错按失败原因、错误码、从站状态和处理说明分组换行显示。弹窗支持复制完整信息；任务卡片在失败时自动展开详情，长内容可滚动查看和复制。本地文件检查失败不显示未执行的 SOEM 返回值或未读取的 AL 状态；下载完成后的激活请求失败会单独标明。

| 错误信息 | 含义 |
| --- | --- |
| `FW001` | 本地固件文件无效，在初始化总线之前拒绝 |
| `FW005` / `FW006` / `FW009` | 未确认 PRE-OP / INIT / BOOT，检查同时显示的 AL 码 |
| `FW007` / `FW008` | BOOT 邮箱参数无效 / 邮箱 SM 写入失败 |
| `FW010, SOEM=0` | 邮箱超时、持续 BUSY、链路异常或 WKC 为 0，没有从站 FoE 错误码 |
| `FW010, SOEM=-10, FoE=0x00008001` | 从站不接受文件名；ECAT2CANFD 要求 `ecat2canfd.bin` |
| `FW010, SOEM=-5` | 从站返回 FoE ERROR，进一步看 FoE 码；`0x8000` 为通用更新错误，`0x8002` 为访问被拒绝 |
| `FW011` | 固件数据已获最终确认，但退出 BOOT 请求发送失败 |
| `FW012` | ECAT2CANFD 容器格式或长度无效；裸单核 BIN 不能用于双核 FoE |

ECAT2CANFD 必须使用配套双核升级包。进入 BOOT 后传输失败，上位机不再发送退出 BOOT 请求，以免触发整机复位；此时不要启动 PDO 运行。重试会重新初始化总线，可能使已有 BOOT 会话退出并复位。当前初始化仍会影响整条链路，请在离线维护状态执行。

固件工程 `build/release/ecat2canfd.bin` 可能是遗留单核产物。客户升级包应取自 `build/release/release/ecat2canfd.bin`，以 `EC2PKG01` 开头并包含配套 M7/M4 镜像。上位机对名为 `ecat2canfd.bin` 的文件先检查包头和镜像长度，不合格时在打开网卡之前报 `FW012`；已识别的 ECAT2CANFD 目标也会在进入 BOOT 前检查文件名。CRC、双核发布标识及 bootloader/布局版本兼容性仍由从站校验，格式 1/2 的发布包需与已安装的 bootloader 配套。

下载成功仅表示已收到 FoE 最终应答并发出退出 BOOT 请求，不代表新版本已安装或通过试运行；ECAT2CANFD 会在退出 BOOT 后自动复位，需重新连接确认版本。固件传输期间进度显示为等待，最终应答后才到 100%。

SOEM 的 FoE 补丁同时修复了 BUSY 处理：写请求、普通数据包和末尾零长度包收到 BUSY 时，都重发原包并等待 ACK，避免提前报告成功。单个未确认请求持续 BUSY 超过 120 秒会失败并保留 BOOT，邮箱单次响应仍使用原有超时。实机测试时需停用同网卡上的其他 EtherCAT 主站；IgH 处于 Idle 时也会持续发帧。

启用 `BUILD_TESTING` 后可构建手动探针 `DynamicxFirmwareHardwareProbe`，它调用与上位机相同的 `FirmwareTool`，输出包 SHA-256、返回码、下载/激活标志和耗时。默认仅显示帮助，显式传入 `--flash` 才会初始化总线和下载，且未加入 CTest。停用同网卡其他主站后，以管理员权限运行：

```sh
build/local-qt/test/DynamicxFirmwareHardwareProbe --flash --adapter eno1 --slave 1 \
    --firmware /path/to/release/ecat2canfd.bin --output /tmp/dynamicx-foe.json
```

探针成功表示下载确认及退出 BOOT 请求成功；重启后需另外确认应用版本和运行状态，JSON 中的 `installationVerified` 保持 `false`。

2026-11-04 已在 Linux / eno1 / 从站 1 实测格式 2 同版本重装：101,952 B 整包通过 SOEM 下载，耗时 2,357 ms，返回值 1、FoE 错误码 0。退出 BOOT 后只读 SWD 验证元数据 sequence=5、CONFIRMED/B，M7/M4 执行区分别 73,792 B / 27,896 B，与升级包逐字节一致；两核心跳递增、fault=0。升级包发布标识为 `9ecab727248b20b90982b2f6725e333a`；本次未取得抓包，跨版本切换及掉电恢复不属于这次 SOEM 实测范围。

### 2. 调试界面

- **主站连接与配置文件加载**：支持刷新网卡、选择网卡、连接/断开主站，并可加载 YAML 配置文件。
- **在线状态监控**：展示电机在线状态列表（含从站分组、CAN Bus、CAN ID、在线/离线状态）。
- **调试日志输出**：集中展示通信与状态变化日志，便于联调定位问题。

### 3. 参数界面

- **从站与功能选择**：支持选择从站类型（当前为 MIT），并加载对应参数面板。
- **MIT电机控制**：测试MIT电机控制，支持原生数据帧发送，参数配置发送。
- **连接状态联动**：根据 EtherCAT 连接状态动态启用/禁用参数下发操作，避免离线误操作。

### DC 测试

在顶部选择测试网卡，打开“DC 测试”，设置周期和偏移后启动。默认周期为 2000 μs、偏移为 0 μs；支持周期 250～1,000,000 μs，偏移绝对值必须小于周期。测试占用独立总线会话，运行时参数锁定，可以停止或取消启动。

测试根据在线 PDO 映射运行，不加载电机配置、不下发电机使能或厂商专用 SDO。它在 PRE-OP 中配置 SYNC0 并回读激活位和周期，再尝试进入 OP。需要额外厂商参数才能进入 DC 应用模式的设备，应先根据设备文档完成对应配置；失败时页面保留从站 AL 状态与原因。

页面显示配置回读、参考时钟、DC 时间、WKC、周期与超期统计，以及各从站的 DC/SYNC0 状态。主机相位误差、周期偏差和遗漏周期反映普通操作系统的调度质量，不代表从站间同步精度或实际 SYNC0 引脚测量结果。

停止后保留历史结果；“重置统计”只清除统计值。停止流程会尝试关闭 SYNC0，无法回读确认时明确显示未确认。实际同步信号可结合设备诊断或示波器验证。

首次使用建议：

- 在测试/调试/参数界面先刷新并选择正确网卡；
- 在调试界面，需先加载 `sample_config/` 下对应 YAML；
- 确认连接状态后再执行测试流程、EEPROM 烧录或参数下发，并观察日志与状态信息。

### ECAT2CANFD

入口位于“DC 测试”下方，共用顶部网卡选择。先在“配置”中设置预期从站数量（默认 1），连接后保持 PRE-OP，并核对在线身份和完整 PDO 映射。支持的固件身份为 Vendor `0`、Product `0xAB125`、Revision `3` / `4`，每个从站双向 PDO 均为 185 字节。升级固件后 ESC EEPROM 可能仍报告 Revision `3`，而在线 SDO `0x1018:03` 为 `4`；两者都需属于上述支持版本，运行行为以在线版本为准，完整 PDO 映射仍逐项校验。

配置页分别编辑每个从站的 CAN0/CAN1：启用、Classic / FD / FD+BRS、仲裁速率、数据速率及三项 options。通过独立串行工作线程逐项写入 `0x2000` / `0x2001` 的子索引 1–5，再写 Apply（6），等待状态（7）并读取错误（8）和实际配置。Revision `4` 必须先停止运行、返回 PRE-OP 后再应用配置；主站在写入任何字段前检查在线版本和运行状态，OP 期间仍可回读。Revision `3` 保留 OP 配置支持：应用前停止目标通道提交，确认空输出周期后写 SDO，完成后发送保持停止。PDO 线程不会等待整个 SDO 事务。草稿只保留在本次界面会话中，回读不会覆盖未应用的编辑。

默认关闭 DC，总线周期为 2000 μs、偏移为 0。可选周期 250–100000 μs，偏移绝对值小于周期；100 ms 上限为该固件独立 200 ms 输出看门狗留出余量。连接、应用配置后“启动运行”进入 OP，“停止运行”返回 PRE-OP 并保留 SDO 连接，“断开”释放网卡。运行期间锁定总线周期/DC 参数。

发送区指定从站、CAN 通道、11 位标准 ID、DLC（0–8）和对应数量的十六进制字节。该固件即使使用 FD 也只支持每槽 8 字节。“发送一次”表示一次有效 PDO 提交；周期发送间隔向上取整为总线周期的整数倍。首次 WKC 异常即停止用户提交，不自动重试。固件没有帧序号或 CAN 发送确认，DC 下同一有效 PDO 可能在多个 SYNC0 时刻被处理，因此界面不能保证 CAN 线上恰好发送一次。

默认显示每个完整 WKC 采样中 VALID=1 的接收槽，带主机采样相对时间、从站和通道，不按 ID/数据内容去重。列表最多保留 10000 条，支持清空及自动跟随；累计/丢弃计数反映主机采样记录，不能代表 CAN 线上无损抓包。固件在一次输入更新内会合并同 ID，只保留每通道最多 9 个 ID。PDO 监视可选择从站，显示 RxPDO（主站→从站）、TxPDO（从站→主站）的全部槽、控制/状态字、GPIO 及完整字节；停止后的数据标记为历史快照。

### 自动测试与实机探针

CMake 配置时启用 `-DBUILD_TESTING=ON`，构建后运行 `ctest --test-dir <build> --output-on-failure`。测试包含原 DC 回归、CAN 协议/配置/发送状态机、PDO/SDO 共享端口同步，以及四档 DPI 下的 QML 布局。Windows 运行应使用本次构建的 `soem_interface.dll`、匹配的 `yaml-cpp.dll`、Qt DLL/QML 插件及系统 Npcap，部署方法见 [打包说明](packaging/README.md)。

`DynamicxCanfdHardwareProbe` 不加入 CTest；无参数仅列出网卡。显式传入 `--adapter <网卡名称> --exercise-config --output <结果.json>` 才连接一个从站，记录 EEPROM/在线身份，回读并重应用原 CAN 配置，检查普通/DC OP 中的并行 SDO 和停止后回读。Revision `4` 在 PRE-OP 重应用配置，在 OP 验证 Apply 按协议返回 `0x08000022`；Revision `3` 保留 OP 重应用测试。加 `--identity-only` 仅验证身份和映射，不进入 OP、不写 CAN 配置。探针仅提交全零应用 PDO，不生成用户 CAN 帧；固件状态切换自身的安全输出行为仍由固件决定。CAN 线侧收发和多从站硬件行为需要相应外设实测。
  
## AppImage 无法挂载时

系统无法使用 FUSE 时，可以解压 AppImage 后运行：

```bash
./文件名.AppImage --appimage-extract
./squashfs-root/AppRun
```
