# GIS-Labs 定制功能说明

## 功能 A：一键生成 SSH 密钥（分支 `gis/ssh-keygen`）

上游 2.8.0 已有 SSH 密钥生成对话框，本定制在其基础上补齐「一键可用」：

| 项目 | 上游 2.8.0 | 定制版 |
| --- | --- | --- |
| 生成的私钥 | 直接写入正在编辑的条目（绕过编辑器，取消也会留下） | 写入编辑器副本，点「确定/应用」才保存，「取消」即丢弃 |
| 公钥 | 只在界面显示 | 另存为附件 `id_ed25519.pub`，并自动复制到剪贴板（公钥不是秘密，不会自动清空剪贴板） |
| SSH Agent 加载 | 需手动勾选 | 自动勾选「数据库打开/解锁时加入代理」和「关闭/锁定时移出代理」 |
| 注释默认值 | 取 `USER` 环境变量，Windows 上为空，只剩 `@主机名` | Windows 上取 `USERNAME`，得到 `用户名@主机名` |

### 主界面入口：新建 SSH 密钥（推荐）

位置（三处，任选其一）：

- 菜单「条目」→「新建 SSH 密钥…」（在「新建条目」下面）
- 工具栏「新建条目」右边的终端图标
- 条目列表右键菜单（选中条目或空白处都有）

点一下即可：

1. 如果还没启用 SSH 代理集成，会先询问是否启用（Windows 上同时选用 OpenSSH 代理）。选「否」也能继续，只建条目不加载。
2. 弹出生成对话框，类型默认 Ed25519，直接确认。
3. 在当前分组里新建条目「SSH Key 用户名@主机名」：
   - 附件 `id_ed25519`（私钥）和 `id_ed25519.pub`（公钥）
   - 备注里是公钥
   - 「解锁时加入代理」「锁定时移出代理」已勾选
4. 公钥已复制到剪贴板；如果代理正在运行，密钥会立即加入代理。
5. 记得保存数据库（Ctrl+S），或开启自动保存。

验证：`ssh-add -l` 能看到新密钥；锁定数据库后再执行，密钥应已移除。

### 在已有条目里生成

编辑条目 →「SSH 代理」页 →「生成」。这个页面只有启用 SSH 代理集成后才显示。

私钥以附件形式存在数据库里、不另加口令（由数据库加密保护）。官方 KeePassXC 打开同一数据库时同样能识别和加载这把密钥。

## 功能 B：一键部署公钥（分支 `gis/deploy-key`）

命令行子命令 `keepassxc-cli deploy-key`，从 SSH 密钥条目取出公钥，部署到服务器、GitHub 或 GitLab。目标可以同时选多个。

```powershell
# 只打印公钥
keepassxc-cli deploy-key my.kdbx "SSH/SSH Key zhou@PC" --print

# 部署到服务器（类似 ssh-copy-id，追加到 ~/.ssh/authorized_keys，重复的不会再加）
keepassxc-cli deploy-key my.kdbx "SSH/SSH Key zhou@PC" --server root@10.0.0.5 -p 22

# 部署到 GitHub：令牌放在条目 "Tokens/GitHub" 的密码字段
keepassxc-cli deploy-key my.kdbx "SSH/SSH Key zhou@PC" --github "Tokens/GitHub"

# 部署到 GitLab：令牌放在密码字段，条目 URL 填实例地址（空则用 https://gitlab.com）
keepassxc-cli deploy-key my.kdbx "SSH/SSH Key zhou@PC" --gitlab "Tokens/GitLab"
```

- 公钥来源：优先用条目 SSH 代理设置指向的密钥（有同名 `.pub` 附件时直接用它），否则用唯一的 `.pub` 附件。
- 标题：GitHub/GitLab 上的密钥标题默认是条目标题，可用 `-t` 指定。
- 令牌权限：
  - GitHub 经典令牌需要 `write:public_key`；细粒度令牌需要「Git SSH keys: write」
  - GitLab 需要 `api`
- 服务器：调用系统自带的 `ssh`（Windows 10/11 自带 OpenSSH 客户端）。登录用你现有的密钥或在终端里输入密码；远端需要 POSIX shell（sh/bash/zsh）。
- 已存在的密钥不会重复添加，会提示「already present / already registered」。
- 数据库只读打开，不会修改数据库。
