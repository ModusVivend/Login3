# Login3 · Visual Studio 2022 源码版

## 第一次打开

1. 使用 Visual Studio Installer 将 VS 2022 更新到 17.14，勾选「.NET 桌面开发」「ASP.NET 和 Web 开发」。确认终端 dotnet --list-sdks 包含 8.0.x，缺少时安装 .NET 8 SDK。无需安装 C++、MFC 或单独的数据库服务。
2. 完整解压，双击 Login3.VS2022.sln。首次打开需要联网还原 NuGet 包。按 Ctrl+Shift+B 生成解决方案。
3. 在启动配置选择 Login3 - API + Desktop，按 F5。若未显示该项，右键解决方案 → 配置启动项目 → 多个启动项目。按顺序将 Login3.Api 和 Login3.Desktop 设为启动，Login3.Contracts 设为无。API 使用 Login3.Api 配置。
4. 切换到服务端控制台。首次初始化时输入两次管理员密码（12–128 位，不显示输入），等出现监听 5187 的消息后再使用桌面窗口。若曾在同一用户下运行 Windows 试用版，将沿用相同数据库和已有 admin 密码。请先关闭旧实例。
5. 在桌面窗口注册测试用户，然后用 admin 登录并选中申请，点击通过。退出后用新账户登录。停止调试请按 Shift+F5。

## 源码入口

| 项目 | 从哪里开始 |
|---|---|
| Login3.Desktop | MainWindow.axaml 编辑界面，Dashboard.cs 设置登录和审批断点 |
| Login3.Api | Program.cs 查看接口，AccountStore.cs 查看 SQLite 事务 |
| Login3.Contracts | Models.cs 查看请求和响应类型 |

使用 TRAE、Qoder 或其他 AI 编辑器时，打开包含解决方案的文件夹，指定先阅读 AGENTS.md 和本说明。建议提示词如下。

> 请先阅读 AGENTS.md 与 README.md，沿着 Dashboard → Contracts → API → AccountStore 梳理本次需求涉及的调用，保持 VS 2022 和 .NET 8 兼容。每次只修改当前需求相关文件，完成后执行构建与回归测试，并说明未验证的内容。

## 命令行备选方式

在解决方案目录运行 dotnet build，然后在两个交互终端分别运行 dotnet run --project Api 和 dotnet run --project Desktop。调试启动配置启用控制台密码提示。非交互启动首次需通过进程环境变量 LOGIN3_ADMIN_PASSWORD 提供初始密码。数据库默认位于 %LOCALAPPDATA%\Login3-v2\login3.db。可通过 LOGIN3_DATA 指定单独的测试目录。Start.ps1 只适用于另行发布的二进制包。

关闭服务后可运行 python tests/smoke.py（Python 3.10+，需 Debug 构建）。它使用临时库，故意触发一次审计写入失败，预期出现一次 500 日志并最终输出 PASS。

## 当前范围

采用 .NET Identity PasswordHasher 和内存会话。角色简化为管理员和普通用户。审批根据账户 ID、状态和版本更新单行，并在同一事务记录操作者。旧端和旧库保持独立。没有导入旧用户、密钥或配置。未移植 Lamport、OTP、找回密码、三类管理员分权、文件、DAC/MAC 和策略管理。未配置远程 TLS、登录限流和生产级审计，禁止暴露到公网。SQLite 文件默认没有加密，需保护本地目录访问权限。
