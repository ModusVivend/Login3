# Login3 项目定义

## 一句话定义

**基于 Lamport 哈希链认证 + Bell-LaPadula 强制访问控制的 C++/C# 双端安全登录与文件管理系统**

## 项目类型

- **性质**: 学术/毕业设计安全原型系统
- **架构**: 客户端-服务器（C/S）
- **平台**: Windows（Win32 + .NET 6.0）
- **语言**: C++17 MFC（客户端）+ C# .NET 6 WinForms（服务端）

## 组件划分

### 1. 服务端 — Login3ServerWinForm（C# .NET 6 WinForms）

| 组件 | 文件 | 职责 |
|------|------|------|
| **传输层** | `NetworkServer.cs` | TCP 监听 8080，行协议（`\n\n` 终止），命令路由 |
| **认证引擎** | `AuthService.cs` | Lamport 哈希链验证（SHA1，N=1000 递减） |
| **策略模型** | `SecurityPolicy.cs` | 密码策略、账户生命周期、访问控制模式（DAC/MAC/Hybrid） |
| **授权引擎** | `NetworkServer.cs` — `EvaluateAuthorization` + `PerformMACCheck` | 角色检查 + BLP 密级检查 |
| **数据层（SQL）** | `DatabaseManager.cs` | SQL Server: Users、AuditLogs，读写连接分离 |
| **数据层（MongoDB）** | `MongoDbManager.cs` | DAC ACL、MAC 密级/分类、用户角色、访问审计 |
| **文件管理** | `FileManager_Simple.cs` + `UserFilePermissionsManager.cs` | 文件 CRUD + RWXO 权限模型 |
| **GUI** | `MainForm.cs` | 服务器管理界面（用户审批、连接状态） |

### 2. 客户端 — Login3（C++ MFC）

| 组件 | 关键文件 | 职责 |
|------|----------|------|
| **主界面** | `Login3Dlg.cpp` | 登录/注册/密码重置状态机 |
| **认证逻辑** | `User.cpp` — `UserManager` | Lamport 哈希计算、挑战值管理、本地用户缓存 |
| **安全管理员** | `AdminUserDlg.cpp` | 用户 CRUD、审批、解锁、角色/密级设置 |
| **系统管理员** | `SystemAdminDlg.cpp` | 角色管理、权限管理（已合并到 AdminUserDlg） |
| **审计管理员** | `AuditLogDlg.cpp` | 日志查看、导出、清除 |
| **文件管理** | `FileManagerDlg.cpp` + `FileManagerClient.cpp` | 文件 CRUD、分享、密级设置 |
| **DAC/MAC 客户端** | `DACClient.cpp` | 网络协议封装：资源 ACL、Capability、角色密级 |
| **网络层** | `NetworkManager.cpp` | TCP Socket 客户端、重试、心跳 |
| **日志系统** | `Log.cpp` — `LogManager` | 本地 `audit_logs.dat` 文件日志 |
| **OTP** | `OTPProvider.cpp` + `OTPSessionManager.cpp` | 邮箱/短信一次性验证码 |
| **邮件** | `SmtpManager.cpp` | SMTP 验证码发送（163 邮箱） |

### 3. 工具

| 组件 | 文件 | 用途 |
|------|------|------|
| **离线密码审计** | `LocalPasswordAuditTool/` | WPF 工具，批量尝试本地口令字典攻击登录协议 |
| **密码哈希生成** | `GenHash.exe` / `GenerateAdminHash.exe` | 预计算 SHA1 哈希 |
| **管理员修复** | `FixAdminPassword.cs` | 直接 SQL 更新 admin 密码 |

## 安全模型

```
┌─────────────────────────────────────────────┐
│              认证层（Authentication）         │
│  Lamport OTP: H^N(pwd+R) → H^{N-1}(pwd+R)  │
│  每次登录后 N 递减，N≤2 强制修改密码          │
├─────────────────────────────────────────────┤
│              授权层（Authorization）          │
│  DAC: ACL + Capability Token（HMAC 签名）    │
│  MAC: Bell-LaPadula（不读上/不写下 + 部门分类）│
│  模式: DAC / MAC / Hybrid（可配置）           │
├─────────────────────────────────────────────┤
│              审计层（Audit）                  │
│  SQL AuditLogs + MongoDB AccessAuditLog      │
│  统一 Schema: Severity/ResourceId/CorrelationId│
├─────────────────────────────────────────────┤
│              数据层（Data）                   │
│  SQL Server: 用户主存、认证账本               │
│  MongoDB:    DAC/MAC 权限、安全标签           │
│  FileManager: 文件实体 + RWXO 权限            │
└─────────────────────────────────────────────┘
```

## 用户角色体系

| 角色 | SQL UserType | MongoDB UserRole | 权限范围 |
|------|-------------|------------------|----------|
| 普通用户 | 0 | 0 | 登录、管理自己的文件、修改密码 |
| 安全管理员 | 1 | 1 | 用户 CRUD、审批、解锁、设置密级/角色 |
| 审计管理员 | 2 | 2 | 查看/导出/清除审计日志 |
| 系统管理员 | 3 | 3 | 全功能：安全管理+角色管理+权限管理 |

## 技术栈清单

| 层 | 技术 |
|----|------|
| 客户端 UI | MFC 对话框、SysListView32、进度条控件 |
| 客户端数据 | ADO (SQLOLEDB)、本地文件 I/O |
| 客户端加密 | CryptoAPI SHA1、SMTP |
| 服务端 UI | .NET 6 WinForms |
| 服务端数据 | System.Data.SqlClient、MongoDB.Driver |
| 服务端加密 | System.Security.Cryptography（SHA1、HMACSHA256） |
| 数据库 | SQL Server（HOS 实例）+ MongoDB |
| 构建 | Visual Studio 2022（v143 工具集）+ .NET SDK |

## 协议摘要

客户端 ↔ 服务端 TCP 协议，`|` 分隔，`\n\n` 终止：

| 命令类别 | 命令示例 |
|----------|----------|
| 认证 | `LOGIN`, `REGISTER_CHECK`, `REGISTER_FINAL`, `VERIFY_PASSWORD`, `CHANGE_PASSWORD` |
| 用户管理 | `GET_ALL_USERS`, `GET_PENDING_USERS`, `ADMIN_UNLOCK_USER` |
| DAC | `DAC_CHECK_PERMISSION`, `DAC_GRANT_PERMISSION`, `DAC_REVOKE_PERMISSION`, `DAC_TRANSFER_OWNERSHIP` |
| MAC | `DAC_SET_SECURITY_LABEL`, `DAC_SET_USER_LABEL`, `DAC_SET_USER_ROLE`, `GET_ACCESS_MODE` |
| Capability | `DAC_GRANT_CAPABILITY`, `DAC_REVOKE_CAPABILITY` |
| 文件 | `FILE_CREATE`, `FILE_READ`, `FILE_EDIT`, `FILE_DELETE`, `FILE_LIST`, `FILE_INFO` |
| 权限 | `FILE_PERM_LIST_ALL`, `FILE_PERM_ADD`, `FILE_PERM_REMOVE` |
