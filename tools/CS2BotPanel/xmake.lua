add_rules("mode.debug", "mode.release")

-- 如果 Qt 不在默认位置，用以下命令指定：
--   xmake f --qt=C:\Qt\6.8.0\msvc2022_64
-- 或者用环境变量 QTDIR / QT

target("CS2BotPanel")
    add_rules("qt.widgetapp")
    set_languages("c++17")

    add_headerfiles("src/core/*.h", "src/ui/*.h")
    add_files("src/core/*.cpp", "src/ui/*.cpp", "src/main.cpp")
    -- Q_OBJECT 宏所在的头文件需要交给 moc 处理
    add_files("src/ui/MainWindow.h")

    -- 源码里的中文需要 UTF-8 编译标志（MSVC / clang-cl 都支持 /utf-8）
    if is_plat("windows") then
        add_cxflags("/utf-8", {force = true})
        -- 防止 Windows.h 的 min/max 宏污染
        add_defines("NOMINMAX", "UNICODE", "_UNICODE")
    end

    -- windeployqt 裁剪：只保留程序真正需要的最小依赖
    --   translations    翻译文件，本程序界面自带中文，不需要
    --   opengl-sw       软渲染兜底（20MB），有正常显卡就用不到
    --   d3d/dxc compiler 系统自带的着色器编译器，Windows 10+ 已内置
    --   compiler runtime vc_redist 安装包（18MB），改用下面的 CRT dll 直拷
    add_values("qt.deploy.flags", "--no-translations", "--no-opengl-sw",
               "--no-system-d3d-compiler", "--no-system-dxc-compiler",
               "--no-compiler-runtime")

    -- 安装后把 MSVC 运行时 dll 直接复制到程序目录（总共约 1MB）。
    -- Qt 官方的 Qt6*.dll 本身动态链接 CRT，所以这几个 dll 不可替代，
    -- 但微软允许应用本地携带，用户无需安装 vc_redist。
    after_install(function (target)
        import("core.tool.toolchain")
        local function warn(msg)
            print("warning: CRT 复制未完成: " .. msg .. "（产物缺少运行时，目标机器可能需要安装 vc_redist）")
        end
        local msvc = toolchain.load("msvc", {plat = target:plat(), arch = target:arch()})
        if not msvc then warn("msvc 工具链加载失败") return end
        local vcvars = msvc:config("vcvars")
        local redistdir = vcvars and vcvars.VCInstallDir
        if not redistdir then warn("VCInstallDir 缺失") return end
        local crtdir = path.join(redistdir, "Redist", "MSVC")
        -- 路径形如 VC/Redist/MSVC/<版本>/x64/Microsoft.VC143.CRT
        -- 多版本共存时取路径排序最大者，避免拷到旧版 CRT
        local best = nil
        for _, dir in ipairs(os.dirs(path.join(crtdir, "*", target:arch(), "Microsoft.VC*.CRT"))) do
            if not best or dir > best then best = dir end
        end
        if not best then warn("Redist CRT 目录不存在") return end
        -- install 后的实际输出目录；bin 子目录不存在时不能退而拷进构建树，
        -- 那样 dist 里照样缺运行时
        local bindir = path.join(target:installdir() or "", "bin")
        if not os.isdir(bindir) then warn("安装输出目录不存在: " .. bindir) return end
        local copied = 0
        for _, dll in ipairs(os.files(path.join(best, "*.dll"))) do
            os.cp(dll, bindir)
            copied = copied + 1
        end
        if copied == 0 then warn("CRT 目录中没有 dll") return end
        print("copied " .. copied .. " CRT dlls from " .. best)
    end)

-- 构建并复制最小运行库的方式：
--   xmake f -m release
--   xmake
--   xmake install -o dist
-- xmake 的 qt 规则会在 install 时自动执行 windeployqt，
-- 只把程序实际依赖的 Qt dll 复制到 dist 目录。
