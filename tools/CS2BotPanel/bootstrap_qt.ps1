# 一键下载并解压 Qt 6.8.0 (msvc2022_64) 的最小依赖。
# 用法: powershell -ExecutionPolicy Bypass -File bootstrap_qt.ps1 [-QtRoot R:\Qt6]
#
# 原理: Qt 官方在线仓库就是普通的 HTTP 目录，直接下载 7z 归档即可，
# 不需要 Qt 账号，也不需要安装器。优先使用清华镜像加速。

param(
    [string]$QtRoot = "R:\Qt6",
    [string]$SevenZip = "D:\Program Files\7-Zip\7z.exe"
)

$ErrorActionPreference = "Stop"

# 镜像列表，按优先级回退
$mirrors = @(
    "https://mirrors.tuna.tsinghua.edu.cn/qt/online/qtsdkrepository/windows_x86/desktop/qt6_680/qt6_680/qt.qt6.680.win64_msvc2022_64",
    "https://mirrors.ustc.edu.cn/qtproject/online/qtsdkrepository/windows_x86/desktop/qt6_680/qt6_680/qt.qt6.680.win64_msvc2022_64",
    "https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt6_680/qt6_680/qt.qt6.680.win64_msvc2022_64"
)

# Widgets 应用的最小必需归档
$archives = @(
    "6.8.0-0-202410030750qtbase-Windows-Windows_11_23H2-MSVC2022-Windows-Windows_11_23H2-X86_64.7z",
    "6.8.0-0-202410030750d3dcompiler_47-x64.7z",
    "6.8.0-0-202410030750opengl32sw-64-mesa_11_2_2-signed_sha256.7z"
)

# 选择可用的镜像
$mirror = $null
foreach ($m in $mirrors) {
    $code = curl.exe -s -o NUL -w "%{http_code}" --connect-timeout 10 "$m/Updates.xml"
    if ($code -eq "200") { $mirror = $m; break }
}
# 镜像根目录的 Updates.xml 在上一层，这里只验证连通性
if (-not $mirror) {
    foreach ($m in $mirrors) {
        $probe = curl.exe -s -o NUL -w "%{http_code}" --connect-timeout 10 "$m/6.8.0-0-202410030750d3dcompiler_47-x64.7z.sha1"
        if ($probe -eq "200") { $mirror = $m; break }
    }
}
if (-not $mirror) { throw "所有 Qt 镜像都不可达" }
Write-Host "使用镜像: $mirror"

New-Item -ItemType Directory -Path "$QtRoot\archives" -Force | Out-Null

# 下载并校验
foreach ($f in $archives) {
    $dst = "$QtRoot\archives\$f"
    if (-not (Test-Path $dst)) {
        Write-Host "下载: $f"
        curl.exe -s -o $dst "$mirror/$f" --connect-timeout 20 --retry 3
    }
    $expected = (curl.exe -s "$mirror/$f.sha1").Trim()
    $actual = (Get-FileHash $dst -Algorithm SHA1).Hash.ToLower()
    if ($expected -ne $actual) { throw "SHA1 校验失败: $f" }
    Write-Host "校验通过: $f"
}

# 解压（归档内部自带 6.8.0/msvc2022_64 前缀，会正确合并）
$dest = "$QtRoot\6.8.0\msvc2022_64"
foreach ($f in $archives) {
    & $SevenZip x "$QtRoot\archives\$f" -o"$dest" -y -bsp0 -bso0 | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "解压失败: $f" }
}

# 拉平嵌套目录
$nested = "$dest\6.8.0\msvc2022_64"
if (Test-Path $nested) {
    robocopy $nested $dest /E /MOVE /NFL /NDL /NJH /NJS | Out-Null
    Remove-Item "$dest\6.8.0" -Recurse -Force -ErrorAction SilentlyContinue
}

if (Test-Path "$dest\bin\qmake.exe") {
    Write-Host "`nQt 6.8.0 就绪: $dest"
    Write-Host "接下来执行:"
    Write-Host "  xmake f -y -m release --qt=`"$dest`""
    Write-Host "  xmake"
    Write-Host "  xmake install -o dist"
} else {
    throw "安装不完整，qmake.exe 未找到"
}
