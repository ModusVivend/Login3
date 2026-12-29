# Login3 兼容版开发约定

本目录是 VS 2022 使用的独立 .NET 8 工程。先阅读 README.md，再打开 Login3.VS2022.sln。不要将仓库上层旧版 MFC、WinForms 工程加入解决方案。

## 修改入口

- Desktop/MainWindow.axaml 负责布局，Dashboard.cs 负责异步命令与界面状态。UI 不直接操作数据库。
- Contracts/Models.cs 定义双端传输类型。接口变更同步检查 API、客户端和 tests/smoke.py。
- Api/Program.cs 负责本机 API 与会话检查。权限依据服务端会话。不要信任客户端传来的操作者身份。
- Api/AccountStore.cs 负责 SQLite。审批按 ID、版本和待审批状态更新单行，和审计同事务提交。保留并发冲突响应和失败回滚测试。
- Api/FirstRun.cs 负责初始密码输入。不要保存明文密码、令牌或真实用户库到仓库。

## 修改后验证

在解决方案目录运行 dotnet build Login3.VS2022.sln，关闭占用 5187 的开发实例后运行 python tests/smoke.py。Windows UI 变化还需在 VS 中手动验收。说明实际测试结果和未验证部分。避免复制同一服务或引入平行数据源。
