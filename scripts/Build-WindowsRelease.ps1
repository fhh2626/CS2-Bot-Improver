#Requires -Version 7.2
[CmdletBinding()]
param(
    [string]$PanelSource = (Join-Path $PSScriptRoot '../tools/CS2BotPanel'),
    [string]$QtDir = $env:QTDIR,
    [string]$DotNet = 'dotnet',
    [string]$Xmake = 'xmake',
    [string]$CMake = 'cmake',
    [ValidatePattern('^Visual Studio ')]
    [string]$CMakeGenerator,
    [string]$BaseZip,
    [string]$WorkRoot = (Join-Path ([IO.Path]::GetTempPath()) 'CS2BotImprover-release'),
    [string]$OutputDirectory
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (!$IsWindows -or ![Environment]::Is64BitProcess) { throw 'Run this script in 64-bit PowerShell on Windows.' }
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$panel = (Resolve-Path -LiteralPath $PanelSource).Path
if (!$OutputDirectory) { $OutputDirectory = Join-Path $repo 'dist/windows' }
$output = [IO.Path]::GetFullPath($OutputDirectory)
$dotnetExe = (Get-Command $DotNet -CommandType Application).Source | Select-Object -First 1
$xmakeExe = (Get-Command $Xmake -CommandType Application).Source | Select-Object -First 1
$cmakeExe = (Get-Command $CMake -CommandType Application).Source | Select-Object -First 1
if (!$QtDir) { throw 'Specify -QtDir or set QTDIR to the Windows x64 MSVC Qt 6 SDK directory.' }
$qt = (Resolve-Path -LiteralPath $QtDir).Path
if (!(Test-Path -LiteralPath (Join-Path $qt 'bin/windeployqt.exe') -PathType Leaf)) { throw "Qt deployment tool missing in $qt" }
if (!(Test-Path -LiteralPath (Join-Path $panel 'xmake.lua') -PathType Leaf)) { throw "Expected the C++/Qt CS2BotPanel checkout at $panel (not the old Tauri Panel)." }

function Invoke-Native([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Build command failed ($LASTEXITCODE): $Program $($Arguments -join ' ')" }
}
function Require-File([string]$Path) {
    if (!(Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Required file missing: $Path" }
}
function Get-Sha([string]$Path) { (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash }
function Copy-Tracked([string]$Source, [string]$Destination, [string[]]$Selected) {
    $gitArgs = @('-C', $Source, 'ls-files', '--') + $Selected
    $files = @(Invoke-Native 'git' $gitArgs)
    if (!$files.Count) { throw "No tracked inputs found in $Source" }
    foreach ($file in $files) {
        $from = Join-Path $Source $file
        $to = Join-Path $Destination $file
        Require-File $from
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
        [IO.File]::Copy($from, $to, $true)
    }
}

$sdks = @(Invoke-Native $dotnetExe @('--list-sdks'))
if (!($sdks -match '^10\.\d+\.\d+\s')) { throw 'A .NET 10 SDK is required. Pass -DotNet if it is not on PATH.' }
$qtVersion = (Invoke-Native (Join-Path $qt 'bin/qmake.exe') @('-query','QT_VERSION')).Trim()
if ($qtVersion -notmatch '^6\.\d+\.\d+$') { throw "Expected Qt 6, found $qtVersion" }
$zipName = 'CS2BotImprover-Windows-x64.zip'
$outputZip = Join-Path $output $zipName
if (Test-Path -LiteralPath $outputZip) { throw "Output already exists. Select an unused -OutputDirectory: $outputZip" }
$work = Join-Path ([IO.Path]::GetFullPath($WorkRoot)) ([Guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($work)
Write-Host "Build workspace: $work"

$baseUrl = 'https://github.com/ed0ard/CS2-Bot-Improver/releases/download/v1.4.10/CS2BotImprover.zip'
$baseSha = '8F6013BE680236E47FF984E85CA9F6D06224E9F6CDE2A293DF7296639028B515'
if ($BaseZip) {
    $inputZip = (Resolve-Path -LiteralPath $BaseZip).Path
} else {
    $inputZip = Join-Path $work 'upstream-v1.4.10.zip'
    Invoke-Native 'curl.exe' @('--fail','--location','--retry','2','--max-time','180','--output',$inputZip,$baseUrl)
}
$verifiedZip = Join-Path $work 'verified-base.zip'
[IO.File]::Copy($inputZip, $verifiedZip)
if ((Get-Sha $verifiedZip) -ne $baseSha) { throw 'Upstream Windows archive does not match the pinned v1.4.10 SHA-256.' }
$base = Join-Path $work 'base'
[IO.Compression.ZipFile]::ExtractToDirectory($verifiedZip, $base)
$stage = Join-Path $work 'package'
$game = Join-Path $stage 'game/csgo'
[void][IO.Directory]::CreateDirectory($game)
foreach ($dir in 'addons','cfg','backup') { Copy-Item -LiteralPath (Join-Path $base $dir) -Destination $game -Recurse }
# Let the engine's grenade-danger handler turn bots and interrupt their aim.
# Omit only the upstream opt-out; the remaining BotAI definitions stay intact.
$botAiData = Join-Path $game 'addons/counterstrikesharp/plugins/BotAI/gamedata.json'
$botAiPatches = [System.Text.Json.Nodes.JsonNode]::Parse([IO.File]::ReadAllText($botAiData)).AsObject()
if (!$botAiPatches.Remove('FlashbangAvoidance_Disable')) { throw 'Expected BotAI flash avoidance opt-out not found.' }
[IO.File]::WriteAllText($botAiData, $botAiPatches.ToJsonString([System.Text.Json.JsonSerializerOptions]@{ WriteIndented = $true }))
# Keep the active gameinfo.gi in the user's existing installation. Only ship mode templates.
foreach ($mode in 'Online','WithBots') { Require-File (Join-Path $game "backup/$mode/gameinfo.gi") }
Copy-Tracked $repo $game @('cfg')
# The standard release uses the normal cfg names; keep rules-unchanged files for manual use.
[IO.File]::Copy((Join-Path $repo 'Commands.txt'), (Join-Path $stage 'Commands.txt'))
[IO.File]::Copy((Join-Path $repo 'LICENSE'), (Join-Path $stage 'LICENSE'))
[IO.File]::Copy((Join-Path $PSScriptRoot 'release/INSTALL.zh-CN.md'), (Join-Path $stage 'INSTALL.zh-CN.md'))

Write-Host 'Packing difficulty presets from repository sources...'
if (!('ReleaseVpk' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'release/VpkArchive.cs') }
$sharedScripts = @('scripts/ai/rush/bt_default.kv3','scripts/ai/retakes/bt_default.kv3',
    'scripts/ai/retakes/modules/bt_defend_bomb_during_defuse.kv3','scripts/ai/retakes/modules/bt_defuse_planted_bomb.kv3')
$difficultyHashes = [ordered]@{}
foreach ($tier in 'Low','Medium','High') {
    $payload = [Collections.Generic.Dictionary[string,byte[]]]::new([StringComparer]::Ordinal)
    $payload.Add('botprofile.db', [IO.File]::ReadAllBytes((Join-Path $repo "overrides/$tier/botprofile.db")))
    $tuning = [IO.File]::ReadAllBytes((Join-Path $repo "overrides/scripts/$tier/bt_config.kv3"))
    foreach ($mode in 'rush','retakes') { $payload.Add("scripts/ai/$mode/bt_config.kv3", $tuning) }
    foreach ($rel in $sharedScripts) { $payload.Add($rel, [IO.File]::ReadAllBytes((Join-Path $repo "overrides/$rel"))) }
    $dir = Join-Path $game "overrides/$tier"
    [void][IO.Directory]::CreateDirectory($dir)
    $vpk = Join-Path $dir 'botprofile.vpk'
    [ReleaseVpk]::Pack($vpk, $payload)
    [ReleaseVpk]::Verify($vpk, $payload)
    $difficultyHashes[$tier] = Get-Sha $vpk
}
if (@($difficultyHashes.Values | Sort-Object -Unique).Count -ne 3) { throw 'Difficulty VPKs must be distinct for the Panel to identify them.' }
[IO.File]::Copy((Join-Path $game 'overrides/Medium/botprofile.vpk'), (Join-Path $game 'overrides/botprofile.vpk'))

function Expand-PinnedSource([string]$Source, [string]$Pin, [string]$Destination, [string]$Patch) {
    # Read the pinned commit, not the actual contents of a submodule checkout.
    $gitDir = Invoke-Native 'git' @('-C',$Source,'rev-parse','--absolute-git-dir')
    $archive = Join-Path $work ('source-' + (Split-Path $Destination -Leaf) + '.zip')
    $gitOptions = @('-c','core.autocrlf=false','-c','core.eol=lf',"--git-dir=$gitDir")
    Invoke-Native 'git' ($gitOptions + @('archive','--format=zip',"--output=$archive",$Pin))
    [IO.Compression.ZipFile]::ExtractToDirectory($archive, $Destination, $true)
    if ($Patch) {
        # Explicit work tree keeps apply isolated even when -WorkRoot is inside a repository.
        Require-File $Patch
        Invoke-Native 'git' ($gitOptions + @('-C',$Destination,"--work-tree=$Destination",'apply','--whitespace=nowarn',$Patch))
    }
}

Write-Host 'Building BotBuy, NadeSystem, BotState and BotAimImprover against the release dependencies...'
$sharedApi = Join-Path $game 'addons/counterstrikesharp/shared/BotControllerApi/BotControllerApi.dll'
Require-File $sharedApi
$pluginHashes = [ordered]@{}
$pluginSources = [ordered]@{}
foreach ($plugin in 'BotBuy','NadeSystem','BotState','BotAimImprover') {
    $relative = "addons/counterstrikesharp/plugins/$plugin"
    $pluginSource = Join-Path $repo $relative
    $buildSource = Join-Path $work "source/$plugin"
    $buildOutput = Join-Path $work "compiled/$plugin"
    $patch = Join-Path $repo "patches/$plugin.patch"
    $pin = Invoke-Native 'git' @('-C',$repo,'rev-parse',":$relative")
    Expand-PinnedSource $pluginSource $pin $buildSource $patch
    $pluginSources[$plugin] = @{ baseCommit = $pin; patchSha256 = (Get-Sha $patch) }
    $argsForBuild = @('build',(Join-Path $buildSource "$plugin.csproj"),'-c','Release','-o',$buildOutput)
    if ($plugin -eq 'NadeSystem') { $argsForBuild += "-p:BotControllerApiPath=$sharedApi" }
    if ($plugin -eq 'BotState') {
        [void][IO.Directory]::CreateDirectory((Join-Path $buildSource 'libs'))
        [IO.File]::Copy($sharedApi, (Join-Path $buildSource 'libs/BotControllerApi.dll'))
    }
    Invoke-Native $dotnetExe $argsForBuild
    foreach ($suffix in '.dll','.deps.json','.pdb') {
        $fileName = "$plugin$suffix"
        $file = Join-Path $buildOutput $fileName
        Require-File $file
        [IO.File]::Copy($file, (Join-Path $game "$relative/$fileName"), $true)
    }
    $pluginHashes[$plugin] = Get-Sha (Join-Path $game "$relative/$plugin.dll")
}

Write-Host 'Building BotVision and its pinned SDK sources...'
$visionRelative = 'addons/BotVision'
$visionSource = Join-Path $repo $visionRelative
$visionBuild = Join-Path $work 'source/BotVision'
$visionCompiled = Join-Path $work 'compiled/BotVision'
$visionPatch = Join-Path $repo 'patches/BotVision.patch'
$visionPin = Invoke-Native 'git' @('-C',$repo,'rev-parse',":$visionRelative")
Expand-PinnedSource $visionSource $visionPin $visionBuild $visionPatch
$sdkRelative = 'src/core/cs2_sdk'
$sdkSource = Join-Path $visionSource $sdkRelative
$sdkBuild = Join-Path $visionBuild $sdkRelative
$sdkPin = Invoke-Native 'git' @('-C',$visionSource,'rev-parse',"${visionPin}:$sdkRelative")
Expand-PinnedSource $sdkSource $sdkPin $sdkBuild
foreach ($library in 'json','metamod-source','s2sdk','spdlog') {
    $libRelative = "libraries/$library"
    $libSource = Join-Path $sdkSource $libRelative
    $libBuild = Join-Path $sdkBuild $libRelative
    $libPin = Invoke-Native 'git' @('-C',$sdkSource,'rev-parse',"${sdkPin}:$libRelative")
    Expand-PinnedSource $libSource $libPin $libBuild
    if ($library -eq 'metamod-source') {
        $khook = 'third_party/khook'
        $khookPin = Invoke-Native 'git' @('-C',$libSource,'rev-parse',"${libPin}:$khook")
        Expand-PinnedSource (Join-Path $libSource $khook) $khookPin (Join-Path $libBuild $khook)
    }
}
$cmakeArgs = @('-S',$visionBuild,'-B',$visionCompiled,'-A','x64')
if ($CMakeGenerator) { $cmakeArgs += @('-G',$CMakeGenerator) }
# Let CMake select its normal installed Visual Studio generator when none was
# requested. A shell-wide Ninja generator is incompatible with -A x64.
$oldCMakeGenerator = $env:CMAKE_GENERATOR
try {
    $env:CMAKE_GENERATOR = $null
    Invoke-Native $cmakeExe $cmakeArgs
} finally { $env:CMAKE_GENERATOR = $oldCMakeGenerator }
Invoke-Native $cmakeExe @('--build',$visionCompiled,'--config','Release','--parallel')
$visionDll = 'addons/BotVision/bin/win64/BotVision.dll'
Require-File (Join-Path $visionCompiled "package/$visionDll")
[IO.File]::Copy((Join-Path $visionCompiled "package/$visionDll"), (Join-Path $game $visionDll), $true)

Write-Host 'Building and deploying the Qt Panel...'
$panelWork = Join-Path $work 'panel-source'
$panelDist = Join-Path $work 'panel-dist'
Copy-Tracked $panel $panelWork @('xmake.lua','src','LICENSE')
Push-Location $panelWork
try {
    Invoke-Native $xmakeExe @('f','-m','release','-a','x64',"--qt=$qt",'-y')
    Invoke-Native $xmakeExe @('-y')
    Invoke-Native $xmakeExe @('install','-o',$panelDist)
} finally { Pop-Location }
$panelBin = Join-Path $panelDist 'bin'
foreach ($file in 'CS2BotPanel.exe','Qt6Core.dll','Qt6Gui.dll','Qt6Widgets.dll','platforms/qwindows.dll','msvcp140.dll','vcruntime140.dll') {
    Require-File (Join-Path $panelBin $file)
}
$panelPath = Join-Path $stage 'Panel'
Copy-Item -LiteralPath $panelBin -Destination $panelPath -Recurse
$panelLicense = Join-Path $panel 'LICENSE'
if (Test-Path -LiteralPath $panelLicense -PathType Leaf) { [IO.File]::Copy($panelLicense, (Join-Path $panelPath 'LICENSE')) }

Write-Host 'Running the packaged Panel in a temporary CS2 directory...'
$checkGame = Join-Path $work 'validation/csgo'
[void][IO.Directory]::CreateDirectory((Split-Path $checkGame))
Copy-Item -LiteralPath $game -Destination $checkGame -Recurse
[IO.File]::Copy((Join-Path $checkGame 'backup/Online/gameinfo.gi'),(Join-Path $checkGame 'gameinfo.gi'))
# A real CS2 install already has this engine directory; no game binaries are shipped.
[void][IO.Directory]::CreateDirectory((Join-Path $checkGame 'bin'))
# Panel backups and settings are relative to the executable, not to the game directory.
$checkPanel = Join-Path $work 'validation/Panel'
Copy-Item -LiteralPath $panelPath -Destination $checkPanel -Recurse
$panelExe = Join-Path $panelPath 'CS2BotPanel.exe'
function Run-PanelTest([string]$Report, [switch]$Write) {
    $info = [Diagnostics.ProcessStartInfo]::new((Join-Path $checkPanel 'CS2BotPanel.exe'))
    $info.UseShellExecute = $false
    $info.WorkingDirectory = $checkPanel
    foreach ($arg in '--selftest',$Report,$checkGame) { $info.ArgumentList.Add($arg) }
    if ($Write) { $info.ArgumentList.Add('--write') }
    $process = [Diagnostics.Process]::Start($info)
    try {
        if (!$process.WaitForExit(30000)) { $process.Kill(); throw 'Panel self-test exceeded 30 seconds.' }
        if ($process.ExitCode -ne 0) { throw "Panel self-test exited with $($process.ExitCode)" }
    } finally { $process.Dispose() }
    Require-File $Report
    $text = Get-Content -Raw -LiteralPath $Report
    if ($text -notmatch '(?m)^valid dir: yes\r?$' -or $text -notmatch '(?m)^missing files: 0\r?$') { throw "Panel rejected the release layout. See $Report" }
    return $text
}
$readReport = Run-PanelTest (Join-Path $work 'panel-read.txt')
if ($readReport -notmatch '(?m)^difficulty: Medium\r?$') { throw 'Panel did not identify the default Medium preset.' }
# The write self-test applies Online mode. Start it in WithBots so a no-op fails this check.
$checkGameInfo = Join-Path $checkGame 'gameinfo.gi'
$onlineSha = Get-Sha (Join-Path $checkGame 'backup/Online/gameinfo.gi')
[IO.File]::Copy((Join-Path $checkGame 'backup/WithBots/gameinfo.gi'), $checkGameInfo, $true)
if ((Get-Sha $checkGameInfo) -eq $onlineSha) { throw 'Online and WithBots templates must differ.' }
$writeReport = Run-PanelTest (Join-Path $work 'panel-write.txt') -Write
if ($writeReport -notmatch '(?m)^difficulty: High\r?$' -or (Get-Sha (Join-Path $checkGame 'overrides/botprofile.vpk')) -ne $difficultyHashes.High -or
    (Get-Sha (Join-Path $game 'overrides/botprofile.vpk')) -ne $difficultyHashes.Medium) { throw 'Panel difficulty switch failed or modified the release stage.' }
if ((Get-Sha $checkGameInfo) -ne $onlineSha) { throw 'Panel failed to restore the Online mode template.' }
if (Test-Path -LiteralPath (Join-Path $panelPath 'userdata')) { throw 'Release Panel must not contain local userdata or self-test backups.' }

$manifest = [ordered]@{
    baseRelease = 'v1.4.10'; baseUrl = $baseUrl; baseSha256 = $baseSha
    repoHead = (Invoke-Native 'git' @('-C',$repo,'rev-parse','HEAD'))
    repoIncludesLocalChanges = (@(Invoke-Native 'git' @('-C',$repo,'status','--porcelain')).Count -gt 0)
    panelHead = (Invoke-Native 'git' @('-C',$panel,'rev-parse','HEAD'))
    panelSourcePrefix = (Invoke-Native 'git' @('-C',$panel,'rev-parse','--show-prefix'))
    panelIncludesLocalChanges = (@(Invoke-Native 'git' @('-C',$panel,'status','--porcelain','--untracked-files=no','--','.')).Count -gt 0)
    qtVersion = $qtVersion; panelSha256 = (Get-Sha $panelExe)
    difficultySha256 = $difficultyHashes; managedPluginSha256 = $pluginHashes; managedPluginSources = $pluginSources
    botVision = @{ baseCommit = $visionPin; patchSha256 = (Get-Sha $visionPatch); sha256 = (Get-Sha (Join-Path $game $visionDll)) }
}
$manifest | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $stage 'release-manifest.json') -Encoding utf8
$tempZip = Join-Path $work $zipName
[IO.Compression.ZipFile]::CreateFromDirectory($stage, $tempZip, [IO.Compression.CompressionLevel]::Optimal, $false)
[void][IO.Directory]::CreateDirectory($output)
[IO.File]::Copy($tempZip, $outputZip, $false)
if ((Get-Sha $outputZip) -ne (Get-Sha $tempZip)) { throw 'ZIP copy verification failed.' }
Write-Host "Created $outputZip"
Write-Host "SHA-256 $(Get-Sha $outputZip)"
