<#
.SYNOPSIS
  GIS-Labs 定制版：本地 Windows x64 编译 KeePassXC（MSVC + vcpkg + 预编译 Qt）。

.DESCRIPTION
  前置条件见 docs/gis/BUILD-WINDOWS.md。脚本会：
    1. 通过 vswhere 进入 VS 2022 x64 开发者环境（cl / cmake / ninja）
    2. 用 vcpkg 清单模式安装 botan、minizip、libqrencode、readline、zlib
    3. 配置、编译，并可选打包 ZIP

.EXAMPLE
  .\utils\gis\build-windows.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64 -VcpkgRoot C:\dev\vcpkg -Package
#>
param(
    [Parameter(Mandatory = $true)][string]$QtDir,
    [Parameter(Mandatory = $true)][string]$VcpkgRoot,
    [string]$BuildDir = "build",
    [ValidateSet("Release", "RelWithDebInfo", "Debug")][string]$Config = "Release",
    [switch]$Package,
    [switch]$Clean
)
$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Set-Location $repo

if (-not (Test-Path "$QtDir\lib\cmake\Qt6")) { throw "QtDir 不是 Qt6 MSVC 安装目录：$QtDir" }
if (-not (Test-Path "$VcpkgRoot\scripts\buildsystems\vcpkg.cmake")) { throw "VcpkgRoot 无效：$VcpkgRoot" }

# 进入 VS 开发者环境
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw "未找到带 C++ 工具的 Visual Studio 2022 / Build Tools" }
    Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
    Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments "-arch=x64 -host_arch=x64" | Out-Null
}

if ($Clean -and (Test-Path $BuildDir)) { Remove-Item -Recurse -Force $BuildDir }

cmake -B $BuildDir -G Ninja `
    "-DCMAKE_BUILD_TYPE=$Config" `
    "-DCMAKE_TOOLCHAIN_FILE=$VcpkgRoot\scripts\buildsystems\vcpkg.cmake" `
    -DVCPKG_TARGET_TRIPLET=x64-windows `
    "-DCMAKE_PREFIX_PATH=$QtDir" `
    -DWITH_TESTS=OFF `
    -DKPXC_FEATURE_DOCS=OFF `
    -DKPXC_FEATURE_UPDATES=OFF `
    "-DCMAKE_PROJECT_INCLUDE=$repo/utils/gis/cmake/GisProjectInclude.cmake"
if ($LASTEXITCODE -ne 0) { throw "cmake 配置失败" }

cmake --build $BuildDir --parallel
if ($LASTEXITCODE -ne 0) { throw "编译失败" }

if ($Package) {
    Push-Location $BuildDir
    try { cpack -G ZIP; if ($LASTEXITCODE -ne 0) { throw "打包失败" } } finally { Pop-Location }
}
Write-Host "完成。可执行文件在 $BuildDir\src\KeePassXC.exe（打包产物在 $BuildDir\*.zip）"
