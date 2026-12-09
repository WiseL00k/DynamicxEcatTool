# 构建安装包与 CI

应用发布版本统一读取 [VERSION](VERSION)，文件内容为不带 `v` 的 `主版本.次版本.修订版本`。下文 `<版本>` 表示该文件的值，安装包名称中的 `v` 由打包脚本添加。发布新版本时修改此文件并提交，CI 会据此生成安装包版本及文件名，无需同步修改本文中的命名示例。

本目录是受 Git 管理的打包入口，旧构建目录中的 `windows-release` 保留不变。Windows 脚本集中在 `windows/`，Ubuntu AppImage/deb 脚本集中在 `linux/`，共用版本文件。Qt、Npcap 等依赖的固定版本独立维护于工作流和各平台的 `dependencies.json`，不随应用发布版本变化。

## Ubuntu 20.04 / 24.04 LTS

Ubuntu CI 与 Windows CI 使用相同的 PR、master 推送、tag 推送和手动触发条件。分别产生 amd64 安装包：

| 构建环境与验证目标 | AppImage | deb |
| --- | --- | --- |
| Ubuntu 20.04 LTS | `DynamicxEcatTool-v<版本>-ubuntu20.04-amd64.AppImage` | `DynamicxEcatTool-v<版本>-ubuntu20.04-amd64.deb` |
| Ubuntu 24.04 LTS | `DynamicxEcatTool-v<版本>-ubuntu24.04-amd64.AppImage` | `DynamicxEcatTool-v<版本>-ubuntu24.04-amd64.deb` |

Ubuntu 24.04 原生构建的程序可能依赖较新 glibc 和 libstdc++，无法直接保证在 20.04 / 22.04 运行。AppImage 不消除这类 ABI 要求，因此保留两套带系统版本后缀的产物，不将 24.04 包声明为兼容 20～24。22.04 尚未列为验证目标。

GitHub 已退役 Ubuntu 20.04 托管 runner；两套任务均由 `ubuntu-24.04` runner 启动对应 Ubuntu 容器。Qt 6.8.3 与 yaml-cpp 0.9.0 分别在目标容器从固定源码提交构建，缓存不跨 Ubuntu 版本复用。Qt、QML、业务动态库、ESI 与示例配置一并打包；Linux 使用 SOEM 的原生 raw socket，无需 Npcap。

流程：安装依赖 → 构建或恢复本系统的 Qt/yaml-cpp → Release 编译 → CTest → linuxdeploy 扫描 `qml/` 部署 → AppImage 与 deb → 上传安装包、`SHA256SUMS` 和 `build-info.json` → 干净同版本容器安装 deb、验证两种载荷启动和 deb 卸载。离屏启动不执行 EtherCAT 实机通信。桌面显示、FUSE 挂载、网卡通信与升级仍需实机验收。

从 **Actions → Ubuntu CI → 对应运行 → Artifacts** 下载带 `ubuntu20.04` 或 `ubuntu24.04` 的附件，保留 14 天。发布附件只包含两个安装包、校验文件与清单，不自动创建 GitHub Release。检查成功需同时查看 Build and Package 与 Clean Install Test；当前 master 必需检查仍为 Windows，未自动增加 Linux 合并门槛。

deb 安装到 `/opt/dynamicx-ecat-tool`，提供 `dynamicx-ecat-tool` 启动命令和桌面入口；系统依赖由实际部署 ELF 的动态链接结果计算，并记录于构建清单。下载并解压对应 Ubuntu 版本的附件后，在文件所在目录执行 `sudo apt install ./下载的文件名.deb`，将文件名替换为实际下载的 deb 名称；通过 `sudo apt remove dynamicx-ecat-tool` 卸载。AppImage 先用 `chmod +x ./文件名.AppImage` 添加执行权限，再用 `./文件名.AppImage` 启动。

EtherCAT 网卡通信需要 root 或相应 raw socket 权限，安装过程不授予 setuid 或系统 capabilities。普通用户可以检查界面启动。Linux 图形部署使用 X11/XWayland，中文字体建议安装 `fonts-noto-cjk`。

固定依赖与工具 URL、SHA256 维护于 `linux/dependencies.json`。工具下载校验失败时停止打包，不自动接受新哈希；包括上游只提供 continuous 发布的 AppImage runtime。维护依赖后应重新执行两套构建与安装验证。

兼容性依据：[AppImage 官方实践](https://docs.appimage.org/reference/best-practices.html)、[Qt Linux 部署](https://doc.qt.io/qt-6.8/linux-deployment.html)、[GitHub Ubuntu 20.04 runner 退役公告](https://github.com/actions/runner-images/issues/11101)。

### AppImage 无法挂载时

如果启动时报 FUSE 错误，先按 Ubuntu 版本安装对应的 FUSE 包，再重新运行原 AppImage。

| 系统 | 安装命令 |
| --- | --- |
| Ubuntu 20.04 LTS | `sudo apt install fuse libfuse2`。系统已使用 FUSE 3 时，只安装 `libfuse2`。 |
| Ubuntu 24.04 LTS | `sudo apt install libfuse2t64` |

如果仍无法挂载或系统无法使用 FUSE，可解包后运行。将 `文件名.AppImage` 替换为实际下载的文件名。

```sh
./文件名.AppImage --appimage-extract
./squashfs-root/AppRun
```

[AppImage 官方 FUSE 排障说明](https://github.com/AppImage/AppImageKit/wiki/FUSE)

## Windows 自动构建

向 `master` 创建、重新打开或更新 PR，推送 `master`，推送任意名称的 tag，以及手动运行 **Windows CI** 都会触发 **Windows Build and Package**。

tag 必须推送到 GitHub 才会触发构建。先提交版本文件修改，再在仓库根目录执行以下 PowerShell 命令，为当前提交创建与版本文件一致的 tag 并推送：

```powershell
$releaseVersion = (Get-Content ./packaging/VERSION -Raw).Trim()
git tag "v$releaseVersion"
git push origin "v$releaseVersion"
```

tag 指向的提交需包含工作流及版本文件修改。tag 构建同样执行测试、打包并上传附件；安装包版本读取该提交的 `packaging/VERSION`，不会从 tag 名称自动解析。

流程：拉取源码和锁定的 SOEM 子模块 → MSVC x64 → Qt 6.8.3 → 构建 yaml-cpp 0.9.0 → Release 编译 → CTest 和安装状态机测试 → Qt 部署 → Inno Setup 6.7.1 → 上传安装包。

使用标准 `windows-2022` runner。Actions 固定 SHA，yaml-cpp 固定提交，Qt 和 yaml-cpp 使用缓存；不需要个人访问令牌或仓库 Secret。`dependencies.json` 记录下载版本和哈希。云端 MSVC/Windows SDK 的补丁版本随 runner 更新，构建清单记录实际版本。

主仓库锁定的 SOEM 提交 `d2b098f` 已发布到 `WiseL00k/SOEM` 的 `codex/windows-ci-dependency` 分支，供全新 checkout 获取；没有改动子模块版本或 SOEM 的 master。该提交在其他远程分支保留前，不应删除这个依赖分支。

在 PR 的 Checks 中打开对应运行，或进入仓库 **Actions → Windows CI → 对应运行 → Artifacts**，下载 `DynamicxEcatTool-v<版本>-windows-amd64-<提交>-<运行编号>-<尝试次数>`。解压后包含：

- `DynamicxEcatTool-v<版本>-amd64.exe`：安装器；内部程序仍叫 `DynamicxEcatTool.exe`。
- 同名 `.exe.sha256`：SHA256 校验文件。
- `build-info.json`：源码提交（含 PR head 与测试合并提交）、工具版本、输入依赖和部署文件哈希。

附件保留 14 天；未签名，不自动发布 GitHub Release。失败日志单独作为 diagnostics 附件保存。任何构建、测试、打包或上传失败均使检查失败。

## 安装流程

安装包包含 Qt/QML、SOEM/yaml-cpp 动态库、默认 ESI、示例 YAML、Microsoft VC++ x64 运行库和 **Npcap 1.87 官方安装器**。用户安装时无需联网下载依赖。

安装向导提供“安装 Npcap（首次安装请勾选）”复选框，并提示“若本机未安装 Npcap，可能会导致程序无法正常运行。”首次安装默认勾选，检测到已安装本软件时默认不勾选，用户可自行更改选择；不自动探测本机是否已有 Npcap。

安装程序先安装 VC++ 运行库。勾选“安装 Npcap”时，从临时目录启动内嵌的 Npcap 官方安装程序并等待用户完成交互安装，随后复制应用文件；未勾选时直接安装应用。Npcap 兼容模式使用 `/winpcap_mode=enforced`。

- Npcap 的许可与安装界面由用户确认，不使用静默安装参数。
- 用户取消、启动失败或安装返回失败时，暂停应用安装，允许重试或取消。
- 需要重启时提示用户，不自动重启电脑。
- 没有网络状态检测、下载进度页或首次安装需联网的提示。

CI 在构建阶段从官方 HTTPS 地址下载固定版本并校验 SHA256，打包前再次校验。本地打包通过 `-NpcapInstallerPath` 提供同版本安装器。Npcap 二进制不提交到 Git 仓库；最终 EXE 内嵌安装器，构建清单的 `embeddedPrerequisites` 记录其哈希。测试提取的用户态 DLL 仅放在临时测试目录，不复制到应用目录；CI 不安装捕获驱动。

参考：[Npcap 安装选项及退出码](https://npcap.com/guide/npcap-users-guide.html)。

## 本地复现

先在 MSVC x64 开发者终端使用 CMake 完成 Release 构建。Qt、yaml-cpp、源码必须来自同一构建配置。

```powershell
# 不安装驱动的打包脚本与状态机测试
./packaging/windows/tests/verify.ps1 `
  -IsccPath 'D:/Program Files/Inno Setup 6/ISCC.exe' `
  -WorkDirectory build/packaging-tests

# 指定实际工具和官方 VC++ x64 安装器；目标目录必须尚不存在
./packaging/windows/package.ps1 `
  -BuildDirectory build/ci-local-windows `
  -OutputDirectory build/package-local `
  -IsccPath 'D:/Program Files/Inno Setup 6/ISCC.exe' `
  -VcRedistPath 'C:/path/to/vc_redist.x64.exe' `
  -NpcapInstallerPath 'C:/path/to/npcap-1.87.exe'
```

输出位于指定目录的 `publish/`；其余是本次暂存文件和日志。加 `-CheckOnly` 只验证输入，不创建输出。Windows 本地打包可用 `-Version '<版本>'` 临时覆盖版本，将占位符替换为不带 `v` 的版本号；此参数不修改版本文件。常规发布修改 `VERSION`，CI 自动使用该文件，不需要手动更改多个文件。

打包依据 `local-runtime-Release.json` 定位输入，核对所属源码目录、PE 架构和复制哈希。Qt 部署扫描 `qml/`，不扫描历史构建目录。DXC 的 x64 `dxcompiler.dll`/`dxil.dll` 配对从 Windows SDK 补齐；VC++ 安装器需微软有效签名、x64、版本至少 14.40。输入缺失时明确失败，不清空或覆盖旧输出。

## 更新依赖与验收

修改 Npcap 版本时，同时更新 `windows/dependencies.json` 中的版本、官方 URL 和 SHA256；重新验证内嵌安装、取消、失败、重启及兼容模式。不得只改 URL 而关闭校验。Inno Setup 和 yaml-cpp 同样通过该文件维护。

自动测试覆盖已有 CTest 与共享的真实 Inno 安装状态机（使用隔离 IO 模拟内嵌安装器的进程与退出码），不会在开发机安装驱动。构建阶段的下载函数及哈希校验另行测试。**不等于已验证真实驱动安装和升级**。

正式发布前在独立 Windows x64 测试机验证：首次离线安装、已有 Npcap 时的交互安装、取消安装、重启要求、从已发布旧版升级、卸载、无 Qt 环境启动、图形显示、网卡枚举和真实 EtherCAT 通信。

## master 合并保护

首次成功运行后，管理员将 **Windows Build and Package** 设为 `master` 必需检查：要求 PR、要求与目标分支保持最新、禁止管理员绕过，禁止强推和删除。无需设置人工批准人数；PR 留给维护者审核且不自动合并。

分支保护是 GitHub 远程设置，并非 YAML 自动配置。检查名必须与实际运行结果一致；以后增加 Linux CI 时再决定是否将其加入必需检查。
