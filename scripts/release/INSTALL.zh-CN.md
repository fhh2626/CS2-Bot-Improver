# 安装 CS2 Bot Improver（Windows x64）

## 全新安装

1. 退出 CS2。通过 Steam 的 **管理 → 浏览本地文件** 找到 CS2，备份安装目录中已有的模组和自定义配置。已有本模组的用户请先按下文的升级步骤处理。
2. 把本包 `game/csgo/` 里的文件合并到已安装 CS2 的 `game/csgo/`。本包没有提供活动的 `gameinfo.gi`，安装时保留游戏原有的文件。`backup/` 中的两套模板来自当前整合包所用的上游版本。
3. 把整个 `Panel/` 文件夹放在方便使用的位置，双击 `CS2BotPanel.exe`。不要单独移动 EXE，Qt 运行库和 `platforms/` 要跟它放在一起。若 Windows 提示缺少 VC++ 运行库，请安装[微软官方 x64 Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe)。
4. 在面板确认 CS2 目录，选择难度和**机器人模式**，然后从面板以 `-insecure` 启动游戏。切换难度或模式前先退出游戏。正式在线匹配前请切回**联机模式**并重启；如果自己曾在 Steam 里设置 `-insecure`，还需要手动移除该启动项。

本包不包含 CS2 游戏本体。游戏更新后如果模板或插件与新版本不兼容，请先恢复 Steam 原版文件，再等待对应版本的整合包。面板的联机模式只切换 `gameinfo.gi`，不会卸载模组或恢复被覆盖的 `cfg/gamemode_*.cfg`。如果要恢复原版规则，请还原自己的备份或用 Steam 验证游戏文件。

## 从旧版升级

1. 退出游戏和旧版面板，记录当前的难度、饰品和人机资料开关以及其他自定义设置。
2. 在 `game/csgo` 下把 `addons/counterstrikesharp/plugins/BotRandomizer`、`addons/BotHider` 以及同位置的 `BotRandomizer_disabled`、`BotHider_disabled`（如果存在）移到游戏目录之外备份。覆盖安装会重新创建启用版目录。如果旧的 `_disabled` 目录还留在原处，面板就无法再次禁用该插件。
3. 按上面的安装步骤合并新文件，把新版 `Panel/` 解压到独立目录。再通过新版面板设回难度和开关。按需把自定义值迁移到新版配置，不要把旧的插件目录或 `core.json` 整个覆盖回去。

## 本包内容

- 面板使用动态链接的 Qt 6。实际版本见 `release-manifest.json`，对应源码与许可见 [Qt 官方归档](https://download.qt.io/archive/qt/) 和 [Qt 许可说明](https://www.qt.io/licensing/open-source-lgpl-obligations)。
- 模组基础依赖来自 [CS2-Bot-Improver v1.4.10 的 Windows 包](https://github.com/ed0ard/CS2-Bot-Improver/releases/tag/v1.4.10)，部分插件和配置由本项目重新构建。组件源码地址见项目的 `.gitmodules` 及上游发布页。
- 本包的构建来源和主要文件 SHA-256 记录在 `release-manifest.json`。打包时使用的目录自检不能替代实际对局验证。
