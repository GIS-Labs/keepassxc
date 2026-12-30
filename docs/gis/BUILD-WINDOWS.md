# GIS-Labs 定制版：仓库约定与 Windows 编译

本仓库是 [keepassxreboot/keepassxc](https://github.com/keepassxreboot/keepassxc) 的私有镜像，仅供个人自用，不分发。

## 分支约定

| 分支 | 用途 |
| --- | --- |
| `main` | 定制版主线（默认分支），基于上游 release tag，叠加我们的改动 |
| `develop`、`release/2.8.x` | 上游分支原样镜像，只做同步，不直接提交 |
| `gis/<功能>` | 每个定制功能一个分支，PR 合并到 `main` |

- 当前基线：上游 tag `2.8.0`。
- 定制文件尽量放在新路径（`docs/gis/`、`utils/gis/`、`.github/workflows/gis-*.yml`），减少和上游冲突。
- 上游的 CodeQL、Copilot Setup Steps 工作流已在仓库设置里禁用（没改文件），避免私有仓库消耗 Actions 分钟。

### 同步上游新版本

```powershell
git fetch upstream --tags
git push origin "refs/remotes/upstream/develop:refs/heads/develop" --tags
git checkout main
git merge <新的上游 tag>   # 例如 2.8.1；解决冲突后推送
```

`upstream` 远程的 push 地址被设成 `DISABLED`，防止误推到上游。

## 方式一：GitHub Actions 编译（推荐）

工作流：`.github/workflows/gis-windows-build.yml`

- 手动触发：仓库 Actions 页 → GIS Windows Build → Run workflow（可选分支），或
  `gh workflow run -R GIS-Labs/keepassxc "GIS Windows Build" --ref <分支>`
- 推送 `gis-v*` 标签（如 `gis-v2.8.0-1`）时自动编译，并建一个 pre-release 附上安装包。
- 产物：`KeePassXC-<版本>-x64.zip`（便携版）和 `.msi`，在运行页的 Artifacts 里下载，保留 14 天。
- 用量：私有仓库 Windows 按 2 倍计分钟。首次编译 vcpkg 依赖较慢，之后命中缓存会快很多。

## 方式二：本地编译

### 1. 一次性准备

1. **Visual Studio 2022 Build Tools**（或 VS 2022），勾选「使用 C++ 的桌面开发」，包含 MSVC v143、Windows SDK、CMake、Ninja。
2. **Qt 6.8.3（MSVC 2022 64-bit）**，额外勾选 Qt Image Formats。两种装法任选：
   - Qt 在线安装器（需 Qt 账号）；或
   - aqtinstall：`pip install aqtinstall` 后执行
     `aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -m qtimageformats -O C:\Qt`
3. **vcpkg**（固定到 `vcpkg.json` 里的 builtin-baseline）：

   ```powershell
   git clone https://github.com/microsoft/vcpkg.git C:\dev\vcpkg
   git -C C:\dev\vcpkg checkout 1600ce2ba1b6b621bfc5a31a785c4963b817a1c7
   C:\dev\vcpkg\bootstrap-vcpkg.bat -disableMetrics
   ```

### 2. 编译

在仓库根目录的 PowerShell 里：

```powershell
.\utils\gis\build-windows.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64 -VcpkgRoot C:\dev\vcpkg -Package
```

- 脚本自动进入 VS x64 开发者环境，首次会由 vcpkg 编译 botan、minizip、libqrencode、readline、zlib（几分钟到十几分钟）。
- 输出：`build\src\KeePassXC.exe`；加 `-Package` 时在 `build\` 下生成 ZIP。
- 本地默认不出 MSI（需要离线文档和 WiX 3）。要 MSI 请用 CI。
- 参数：`-Config RelWithDebInfo|Debug`、`-Clean`（清空 build 目录）。

## 编译选项说明

| 选项 | 值 | 原因 |
| --- | --- | --- |
| `KPXC_FEATURE_UPDATES` | OFF | 定制版不提示升级到官方版 |
| `KPXC_FEATURE_DOCS` | 本地 OFF，CI ON | 本地免装 asciidoctor；MSI 的开始菜单快捷方式指向离线手册，所以 CI 开启以便产出 MSI |
| `WITH_TESTS` | OFF | 缩短编译时间；开发功能时可打开 |
| `CMAKE_PROJECT_INCLUDE` | `utils/gis/cmake/GisProjectInclude.cmake` | 用预编译 Qt 时，上游不会把 vcpkg 依赖的 DLL 打进安装包；这个文件补上，且不改上游 CMake 文件 |

## 注意事项

- **数据库兼容**：定制不改加密算法和数据库格式，官方版 KeePassXC 能打开同一个数据库。
- **未签名**：产物没有代码签名，首次运行会有 SmartScreen 提示，选「仍要运行」即可。
- **MSI 会替换官方版**：MSI 沿用上游的 UpgradeCode，安装时会升级/替换已装的官方 KeePassXC（配置和数据库不受影响）。想和官方版并存就用 ZIP 便携版。
