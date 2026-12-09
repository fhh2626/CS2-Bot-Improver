# 构建 Windows 整合包

发布入口是主仓库的 `scripts/Build-WindowsRelease.ps1`。它不修改 CS2 安装，也不上传 GitHub Release。

## 准备

- Windows x64、PowerShell 7.2 或更高版本、Git、xmake、CMake 3.20 或更高版本、Visual Studio C++ 构建工具和 Windows SDK。CMake 版本须支持本机安装的 Visual Studio。
- Qt 6 的 `msvc2022_64` SDK，以及 .NET 10 SDK。
- 新的 C++/Qt 面板源码已在主仓库的 `tools/CS2BotPanel`，不需要额外检出面板仓库。仍可用 `-PanelSource` 指定另一个 Git 源码目录。旧的 `Panel` 子模块不参与构建。

在主仓库初始化需要重新编译的插件和 BotVision SDK。只需要下面这些路径，无需递归下载 SDK 的测试依赖。

```powershell
git submodule update --init -- addons/counterstrikesharp/plugins/BotBuy addons/counterstrikesharp/plugins/NadeSystem addons/counterstrikesharp/plugins/BotState addons/counterstrikesharp/plugins/BotAimImprover addons/BotVision
git -C addons/BotVision submodule update --init -- src/core/cs2_sdk
git -C addons/BotVision/src/core/cs2_sdk submodule update --init -- libraries/json libraries/metamod-source libraries/s2sdk libraries/spdlog
git -C addons/BotVision/src/core/cs2_sdk/libraries/metamod-source submodule update --init -- third_party/khook
```

在主仓库运行：

```powershell
pwsh -File .\scripts\Build-WindowsRelease.ps1 -QtDir 'C:\Qt\6.8.0\msvc2022_64'
```

可以通过 `QTDIR` 提供 Qt SDK 路径，通过 `-DotNet`、`-Xmake` 和 `-CMake` 指定不在 `PATH` 中的工具。CMake 默认选择已安装的 Visual Studio 生成器，忽略环境中的 `CMAKE_GENERATOR`。如需指定版本，使用 `-CMakeGenerator 'Visual Studio 17 2022'` 等选项。默认下载并校验固定的上游 Windows 包；如果已有下载，可用 `-BaseZip` 传入，仍会核对 SHA-256。编译插件需要访问 NuGet，或者使用已有的包缓存。默认输出 `dist/windows/CS2BotImprover-Windows-x64.zip`。使用 `-OutputDirectory` 可另选目录，已有同名成品不会被覆盖。`-WorkRoot` 可以指定临时工作目录的上级位置，脚本会保留每次运行的独立目录供排查。

脚本从仓库中的 `.db` 和 `.kv3` 生成三档 VPK，再构建 BotBuy、NadeSystem、BotState、BotAimImprover、BotVision 和面板。插件源码从子模块固定提交提取到临时目录，再应用主仓库 `patches/` 内的补丁。子模块里的未提交修改不参与构建。其余配置、补丁和面板使用当前工作区文件。其他插件、公共运行库及模式模板来自固定的上游包。公开发布前，应从可访问的固定提交构建，并确认 `release-manifest.json` 记录了正确的版本来源及哈希。

脚本会验证 VPK 内容并在独立临时目录运行打包版面板的检测及难度切换自检。公开发布前还需在干净的 Windows 环境和匹配版本的独立 CS2 安装中验证启动、插件实际加载、三档实局行为和联机模式恢复，并核对 Qt、面板及各随包组件的再分发许可和对应源码。
