# CS2BotPanel (C++ / Qt 开源重写版)

用 C++ + Qt + xmake 重写的 CS2-Bot-Improver 控制面板，替代未开源的 `Panel.exe` 后端。
所有操作都是透明的文件复制与文本编辑，源码全部可见。

## 原理

逆向分析与实际文件比对证实，原版 Panel 的后端本质上只做三类事情：

| 功能 | 实际行为 |
| --- | --- |
| 切换难度 | 把 `overrides/<Low\|Medium\|High>/botprofile.vpk` 复制为 `overrides/botprofile.vpk` |
| 切换模式 | 把 `backup/<Online\|WithBots>/gameinfo.gi` 复制为 `gameinfo.gi`（WithBots 版多出 `Game csgo/overrides/botprofile.vpk` 和 `Game csgo/addons/metamod` 两条搜索路径） |
| 规则与预设 | 直接编辑 `cfg/my_bot_*_config.cfg` 中的键值行 |
| 启动游戏 | 调用 `steam.exe -applaunch 730 <参数>`，机器人模式附加 `-insecure` |

本程序完全复现以上行为，并在首次修改任何文件之前，把原始版本镜像备份到
`userdata/backups/` 下（便携模式，全部数据都在程序目录内）。

## 构建

依赖：
- Windows + MSVC（xmake 会自动检测）
- Qt 6（msvc2022_64 或更新）
- xmake

```bash
# 如果 Qt 不在默认搜索路径，先指定 Qt 位置（只需一次）
xmake f --qt=C:\Qt\6.8.0\msvc2022_64

# 编译 release 版本
xmake f -m release
xmake

# 安装到 dist 目录，xmake 的 qt 规则会自动运行 windeployqt，
# 只复制程序实际依赖的最小 Qt dll 集合
xmake install -o dist
```

最终的 `dist/` 目录包含 `CS2BotPanel.exe` 和全部必需的 Qt 运行库，
整个目录拷贝到任何位置都能直接运行，不依赖系统 Qt 环境。

## 功能对照

- [x] 自动检测 CS2 目录（注册表 + libraryfolders.vdf）
- [x] 文件完整性验证（与原版 Panel 二进制中提取的清单一致）
- [x] 联机/机器人模式切换（含 CS2 更新覆盖 gameinfo.gi 后的状态识别）
- [x] Low / Medium / High 难度切换（SHA-256 比对识别当前难度）
- [x] 瞄准预设（mixed/head/body）
- [x] 投掷物预设（off/less/normal/more/max）
- [x] 规则编辑（加时、友伤、搭人梯、连跳、C4 时间、燃烧伤害倍率）
- [x] 掉刀设置（按键、20 种刀可选）
- [x] 人机饰品开关（BotRandomizer / BotHider）
- [x] 一键启动 CS2
- [x] 配置备份与一键重置

## 与原版 Panel 的差异说明

- 投掷物与瞄准预设的持久化方式：由于原版后端未开源，且在实际安装目录中
  找不到任何 `bot_nades` 的落盘记录，本程序采用最直接透明的方式，
  把 `bot_nades <值>` 与 `bot_aim <值>` 写入三个 `my_bot_*_config.cfg`
  （它们会被所有人机模式的 gamemode cfg 执行，执行时插件已加载）。
- 搭人梯规则映射为 `sv_standable_normal`（是否允许站在队友头上）。
- 原版 Panel 按饰品类别（皮肤/刀/手套/印花/挂件/探员/音乐盒）分别开关，
  但 BotRandomizer 插件本身不支持按类别配置，本程序提供插件级总开关。
