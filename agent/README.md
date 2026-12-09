# AI 开发资料

后续 AI 开发可在这里维护可共享的调查笔记、改动背景和验证记录。当前用法、构建流程和部署说明见[项目首页](../README.md)。

| 目录 | 内容 |
| --- | --- |
| [archive/tutorial/](archive/tutorial/) | 旧版界面教程与截图，供回查历史操作流程 |
| `local/` | Git 忽略的本地探针、日志、实验脚本和生成物 |

正式自动测试和硬件探针位于 [test/](../test/)。本地归档按来源保留路径。早期源码目录内的生成物在 `local/legacy-build/`，旧测试和独立探针在 `local/legacy-tests/`，调试脚本和记录在 `local/bench/build/`。复用依赖旧相对路径的脚本时，可将所需文件恢复到原位置。
