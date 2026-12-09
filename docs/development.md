# 开发与测试

## 构建

- Git、CMake 3.28 或更新版本（SOEM 子模块要求），以及 Ninja。
- 支持 C++17 的工具链。Windows 使用 Visual Studio 2022 的 MSVC x64 开发者终端和 Windows SDK，Ubuntu 使用 GCC/G++。
- Qt 6 的 `Core`、`Quick`、`QuickControls2`，以及与应用工具链和架构匹配的 `yaml-cpp`。Windows 和 Ubuntu CI 均使用 Qt 6.8.3。
- 启用测试还需 Qt 的 `Test` 和 `QuickTest`。

在仓库根目录执行以下命令，将 `CMAKE_PREFIX_PATH` 换成本机 Qt 与 yaml-cpp 安装前缀。若 CMake 已能找到两者，可省略此参数。

```sh
git submodule update --init --recursive
cmake -S . -B build/local -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=/path/to/qt;/path/to/yaml-cpp"
cmake --build build/local --parallel
```

运行 `build/local/DynamicxEcatTool.exe`（Windows）或 `build/local/DynamicxEcatTool`（Linux）需要对应的 Qt 运行库和 QML 插件。Windows 网卡通信使用 WinPcap API 兼容模式的 Npcap。打包部署和 Ubuntu 的 CI 复现方式见[打包说明](../packaging/README.md)。

## 自动测试

CMake 配置时加入 `-DBUILD_TESTING=ON`，构建完成后运行以下命令。

```sh
ctest --test-dir build/local -C Release --output-on-failure --no-tests=error
```

CTest 覆盖 SOEM 补丁与共享端口同步、总线周期运行、FoE、DC、ECAT2CANFD、达妙电机、IMU 和错误本地化。Qt Quick 测试以 100%、125%、150%、200% 四档缩放离屏运行。Windows 可使用系统 Npcap 提供测试依赖的用户态 DLL，Windows CI 从固定版本安装器提取这些 DLL。

## 实机探针

启用测试后，下列探针也会在 `build/local/test/` 构建。它们由开发者按需运行。

| 可执行文件 | 操作 |
| --- | --- |
| `DynamicxCanfdHardwareProbe` | 无参数时列出网卡。传入 `--adapter <网卡名称>` 连接一个从站，检查 PRE-OP、普通/DC OP 中的 SDO 和停止后回读。`--identity-only` 仅检查身份与映射。`--exercise-config` 在 PRE-OP 重应用原配置。进入 OP 后，Revision `3` 验证重应用，Revision `4` 验证 Apply 返回 `0x08000022`。`--output <结果.json>` 保存报告。 |
| `DynamicxDamiaoHardwareProbe` | 通过达妙电机页面对应的控制器验证一个 ECAT2CANFD 从站。`--adapter <网卡描述子串>` 需唯一匹配网卡，省略时用 `2.5GbE` 匹配。可选 `--exercise-config`、`--verify-legacy-rejection` 和 `--output <结果.json>`。 |
| `DynamicxFirmwareHardwareProbe` | 默认显示帮助。传入 `--flash` 会操作目标从站，详见[固件探针用法](firmware.md#手动探针)。 |

CAN 相关探针验证会话、配置和状态，CAN 线侧收发、多从站及电机控制需连接对应外设实测。
