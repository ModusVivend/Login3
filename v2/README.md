# Login3 v2 · 本机试用版

在同一台电脑运行 Avalonia 和 ASP.NET Core。只有服务端访问 SQLite，无需安装 SQL Server、MongoDB 或独立数据库服务。适合小规模单机验证。数据库文件默认位于系统用户的本地应用数据目录 Login3-v2/login3.db。Windows 下即 `%LOCALAPPDATA%\Login3-v2\login3.db`。备份前先退出应用，再复制整个数据目录。

## Windows x64 发布包

解压到本机目录，在该目录的 PowerShell 中运行 `.\Start.ps1`。脚本仅用于已发布的目录，需系统允许本地 PowerShell 脚本。首次输入 12–128 位管理员密码，输入时不会显示。脚本启动 API 后打开桌面窗口，关闭窗口会停止 API。若策略禁止脚本，可按下方方式设置环境变量后手动依次启动 Api 和 Desktop 目录中的 exe。发布包自带 .NET 运行时，未进行代码签名。仅用测试数据。

1. 新建一个普通账户。用户名支持中文、英文字母、数字和下划线，限 3–32 位。
2. 用 admin 和首次设置的密码登录。选中申请后通过或拒绝，检查下方最近 100 条审批记录。拒绝后用户名仍保留。
3. 退出，再以已通过的账户登录。普通用户页当前仅用于确认账户状态。
4. 重启后数据保留。服务重启或登录 30 分钟后会话失效。

## 从源码运行

需要 .NET 10 SDK。在 v2 下执行 `dotnet build`。首次运行服务端时在 PowerShell 设置环境变量，避免在命令历史里记录密码。

```powershell
$secret = Read-Host 'Admin password (12-128 characters)' -AsSecureString
$env:LOGIN3_ADMIN_PASSWORD = [System.Net.NetworkCredential]::new('', $secret).Password
try { dotnet run --project Api } finally { Remove-Item Env:LOGIN3_ADMIN_PASSWORD }
```

另开终端，在 v2 下执行 `dotnet run --project Desktop`。后续启动已初始化的库无需设置密码变量。服务端地址固定为 http://127.0.0.1:5187。关闭服务后可执行 `python3 tests/smoke.py`，需要 Python 3.10+ 和 Debug 构建。测试使用临时库并主动模拟一次写入失败，预期出现一次 500 日志，最后应输出 PASS。

## 当前范围

采用 .NET Identity PasswordHasher 和内存会话。角色简化为管理员和普通用户。审批根据账户 ID、状态和版本更新单行，并在同一事务记录操作者。旧端和旧库保持独立。没有导入旧用户、密钥或配置。未移植 Lamport、OTP、找回密码、三类管理员分权、文件、DAC/MAC 和策略管理。未配置远程 TLS、登录限流和生产级审计，禁止暴露到公网。SQLite 文件默认没有加密，需保护本地目录访问权限。
