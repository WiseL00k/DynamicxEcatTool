# FoE 固件升级

在“测试与烧录”选择目标从站地址和配套 BIN。升级应安排在离线维护时段，并停用同网卡上的其他 EtherCAT 主站。IgH 在 Idle 时仍可能发帧。初始化会影响整条链路。

## ECAT2CANFD 双核升级包

使用适配已安装 bootloader 的正式发布包。固件工程的发布路径为 `build/release/release/ecat2canfd.bin`，包以 `EC2PKG01` 开头并包含 M7、M4 两个镜像。上位机预检名为 `ecat2canfd.bin` 的本地文件的包头和长度，在进入 BOOT 前校验已识别 ECAT2CANFD 从站所用的文件名和容器格式。CRC、双核发布标识以及 bootloader 与布局版本兼容性由从站校验。

传输期间显示等待，收到 FoE 最终应答后进度达到 100%。传输成功后上位机请求退出 BOOT，ECAT2CANFD 随后复位。重新连接后应确认版本和运行状态。传输失败时会保留 BOOT 现场，此时请保持 PDO 停止。重试会重新初始化总线，已有 BOOT 会话可能因此退出并复位。

## 定位失败

日志、错误弹窗和任务结果显示阶段码、实际取得的 SOEM 返回值、从站 FoE 错误码和 AL 状态。可复制完整错误，代码也可通过 `FirmwareTool::lastResult()` 查询结构化结果。单个未确认请求持续 BUSY 超过 120 秒时失败，SOEM 在等待期间会重发原包并等待 ACK。

| 错误信息 | 含义 |
| --- | --- |
| `FW001` | 本地固件文件无效 |
| `FW005` / `FW006` / `FW009` | 未确认 PRE-OP、INIT 或 BOOT，查看 AL 错误码 |
| `FW007` / `FW008` | BOOT 邮箱参数无效或邮箱 SM 写入失败 |
| `FW010, SOEM=0` | 邮箱超时、持续 BUSY、链路异常或 WKC 为 0 |
| `FW010, SOEM=-10, FoE=0x00008001` | 从站拒绝文件名，ECAT2CANFD 使用 `ecat2canfd.bin` |
| `FW010, SOEM=-5` | 从站返回 FoE ERROR，`0x8000` 为通用更新错误，`0x8002` 为访问被拒绝 |
| `FW011` | 下载获确认，退出 BOOT 请求发送失败 |
| `FW012` | ECAT2CANFD 双核升级包格式或长度无效 |

## 手动探针

`DynamicxFirmwareHardwareProbe` 与上位机使用同一个 `FirmwareTool`，记录包 SHA-256、返回码、下载和激活标志及耗时。添加 `--flash` 后会对实际从站编程，以下以 Linux 网卡 `eno1` 为例。

```sh
./build/local/test/DynamicxFirmwareHardwareProbe --flash --adapter eno1 --slave 1 \
    --firmware /path/to/release/ecat2canfd.bin --output /tmp/dynamicx-foe.json
```

探针报告的成功覆盖下载确认和退出 BOOT 请求，重启后的安装结果需另行验证。构建方式见[开发与测试](development.md)。

## 历史实机记录

2026 年 11 月 4 日，在 Linux / eno1 / 从站 1 上完成格式 2 同版本重装。整包 101,952 B，下载耗时 2,357 ms，SOEM 返回 1、FoE 错误码为 0。退出 BOOT 后经只读 SWD 验证，元数据为 sequence=5、CONFIRMED/B，M7 和 M4 执行区分别为 73,792 B 和 27,896 B，与升级包逐字节一致，两核心跳递增，fault=0。包发布标识为 `9ecab727248b20b90982b2f6725e333a`。该记录覆盖同版本重装及重启后的读取检查。
