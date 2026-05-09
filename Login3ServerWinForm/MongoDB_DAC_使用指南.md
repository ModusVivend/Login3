# MongoDB自主访问控制（DAC）系统使用指南

## 📋 目录
1. [系统概述](#系统概述)
2. [环境要求](#环境要求)
3. [安装配置](#安装配置)
4. [核心概念](#核心概念)
5. [API使用说明](#api使用说明)
6. [示例代码](#示例代码)
7. [常见问题](#常见问题)

---

## 系统概述

本系统实现了基于MongoDB的**自主访问控制（Discretionary Access Control, DAC）**机制，允许资源所有者自主决定谁可以访问其资源以及拥有什么权限。

### 主要特性

✅ **灵活的权限管理** - 支持读、写、执行、删除、管理五种权限类型  
✅ **权限传递** - 拥有管理权限的用户可以授权给其他用户（DAC核心特性）  
✅ **所有权转移** - 资源所有者可以转移所有权  
✅ **公开资源** - 支持设置资源为公开，所有人可读  
✅ **完整审计** - 记录所有访问尝试和权限变更  
✅ **高性能** - 基于MongoDB索引优化查询性能  

---

## 环境要求

### 必需组件
- **.NET 6.0** 或更高版本
- **MongoDB 4.0+**（本地或云服务）
- **MongoDB.Driver** NuGet包（已在项目中配置）

### MongoDB安装

**Windows:**
```powershell
# 下载MongoDB Community Server
# https://www.mongodb.com/try/download/community
# 安装后启动服务
net start MongoDB
```

**检查MongoDB是否运行:**
```powershell
# 连接到MongoDB Shell
mongosh
# 或
mongo
```

---

## 安装配置

### 1. NuGet包已自动配置

项目文件`Login3ServerWinForm.csproj`已包含：
```xml
<PackageReference Include="MongoDB.Driver" Version="2.23.1" />
```

### 2. 配置MongoDB连接

编辑 `mongodb_config.txt` 文件：

```ini
# 本地MongoDB（默认）
ConnectionString=mongodb://localhost:27017
DatabaseName=LoginDB_DAC

# 带认证的MongoDB
# ConnectionString=mongodb://username:password@localhost:27017

# MongoDB Atlas云服务
# ConnectionString=mongodb+srv://username:password@cluster.mongodb.net
```

### 3. 初始化数据库

```csharp
using Login3ServerWinForm;

// 创建MongoDB管理器实例（自动连接并创建索引）
var mongoManager = new MongoDbManager();

// 检查连接状态
if (mongoManager.IsConnected)
{
    Console.WriteLine("MongoDB连接成功！");
}
```

---

## 核心概念

### 权限类型（AccessControlType）

| 权限 | 值 | 说明 |
|------|---|------|
| Read | 1 | 读取资源 |
| Write | 2 | 修改资源 |
| Execute | 4 | 执行资源（如运行程序、调用API） |
| Delete | 8 | 删除资源 |
| Admin | 16 | 管理权限（包括授权给他人） |

可以使用位运算组合权限：
```csharp
// 读+写权限
var permission = AccessControlType.Read | AccessControlType.Write;

// 全部权限
var allPermissions = AccessControlType.Read | AccessControlType.Write | 
                     AccessControlType.Execute | AccessControlType.Delete | 
                     AccessControlType.Admin;
```

### 资源类型（ResourceType）

| 类型 | 说明 |
|------|------|
| File | 文件资源 |
| Database | 数据库资源 |
| API | API接口资源 |
| Feature | 功能模块资源 |
| Report | 报表资源 |

### 访问控制列表（ACL）

每个资源都有一个ACL，包含：
- **资源ID** - 唯一标识
- **资源名称** - 可读名称
- **所有者** - 创建资源的用户
- **用户权限表** - 每个用户的权限映射
- **是否公开** - 公开资源所有人可读

---

## API使用说明

### 1. 资源管理

#### 创建资源
```csharp
bool success = mongoManager.CreateResource(
    resourceId: "file_001",
    resourceName: "机密文档.docx",
    resourceType: ResourceType.File,
    owner: "alice"
);
```

#### 删除资源
```csharp
// 需要Delete权限
bool success = mongoManager.DeleteResource(
    resourceId: "file_001",
    requestUser: "alice"
);
```

#### 获取资源ACL
```csharp
var acl = mongoManager.GetResourceACL("file_001");
Console.WriteLine($"所有者: {acl.Owner}");
Console.WriteLine($"是否公开: {acl.IsPublic}");
```

#### 查询用户资源
```csharp
// 获取用户拥有的资源
var ownedResources = mongoManager.GetUserOwnedResources("alice");

// 获取用户可访问的资源（至少有读权限）
var accessibleResources = mongoManager.GetUserAccessibleResources(
    username: "alice",
    minPermission: AccessControlType.Read
);
```

### 2. 权限管理

#### 授予权限（DAC核心）
```csharp
// alice授予bob读取权限
bool success = mongoManager.GrantUserPermission(
    resourceId: "file_001",
    targetUser: "bob",
    permission: AccessControlType.Read,
    requestUser: "alice"  // 请求者必须是所有者或有Admin权限
);

// 授予多个权限
mongoManager.GrantUserPermission(
    resourceId: "file_001",
    targetUser: "charlie",
    permission: AccessControlType.Read | AccessControlType.Write,
    requestUser: "alice"
);
```

#### 撤销权限
```csharp
bool success = mongoManager.RevokeUserPermission(
    resourceId: "file_001",
    targetUser: "bob",
    permission: AccessControlType.Write,
    requestUser: "alice"
);
```

#### 检查权限
```csharp
bool canRead = mongoManager.CheckPermission(
    resourceId: "file_001",
    username: "bob",
    permission: AccessControlType.Read
);

if (canRead)
{
    // 允许访问
}
else
{
    // 拒绝访问
}
```

#### 转移所有权
```csharp
// 只有所有者可以转移
bool success = mongoManager.TransferOwnership(
    resourceId: "file_001",
    newOwner: "bob",
    requestUser: "alice"  // 必须是当前所有者
);
```

#### 设置公开资源
```csharp
// 公开资源所有人可读
bool success = mongoManager.SetResourcePublic(
    resourceId: "file_001",
    isPublic: true,
    requestUser: "alice"
);
```

### 3. 审计日志

#### 记录访问尝试
```csharp
mongoManager.LogAccessAttempt(
    username: "bob",
    resourceId: "file_001",
    resourceName: "机密文档.docx",
    action: "READ",
    granted: true,
    details: "正常访问",
    ipAddress: "192.168.1.100"
);
```

#### 查询审计日志
```csharp
// 获取用户的访问日志
var userLogs = mongoManager.GetUserAccessLogs("bob", limit: 50);

// 获取资源的访问日志
var resourceLogs = mongoManager.GetResourceAccessLogs("file_001", limit: 50);

// 获取时间范围内的所有日志
var allLogs = mongoManager.GetAllAccessLogs(
    startTime: DateTime.Now.AddDays(-7),
    endTime: DateTime.Now,
    limit: 1000
);
```

### 4. 统计信息

```csharp
string stats = mongoManager.GetStatistics();
Console.WriteLine(stats);
```

---

## 示例代码

### 完整示例：文档共享系统

```csharp
using Login3ServerWinForm;

class DocumentSharingExample
{
    private MongoDbManager _dac;

    public DocumentSharingExample()
    {
        _dac = new MongoDbManager();
    }

    public void ShareDocument()
    {
        // 1. Alice创建文档
        _dac.CreateResource("doc_123", "项目计划.docx", ResourceType.File, "alice");
        
        // 2. Alice授予Bob读取权限
        _dac.GrantUserPermission("doc_123", "bob", AccessControlType.Read, "alice");
        
        // 3. Bob尝试读取（应该成功）
        if (_dac.CheckPermission("doc_123", "bob", AccessControlType.Read))
        {
            Console.WriteLine("Bob可以读取文档");
            _dac.LogAccessAttempt("bob", "doc_123", "项目计划.docx", "READ", true);
            // ... 实际读取操作
        }
        
        // 4. Bob尝试修改（应该失败）
        if (!_dac.CheckPermission("doc_123", "bob", AccessControlType.Write))
        {
            Console.WriteLine("Bob无法修改文档");
            _dac.LogAccessAttempt("bob", "doc_123", "项目计划.docx", "WRITE", false, "权限不足");
        }
        
        // 5. Alice授予Bob管理权限，允许Bob授权给他人
        _dac.GrantUserPermission("doc_123", "bob", AccessControlType.Admin, "alice");
        
        // 6. Bob现在可以授权给Charlie（权限传递 - DAC特性）
        _dac.GrantUserPermission("doc_123", "charlie", AccessControlType.Read, "bob");
        
        // 7. 查看审计日志
        var logs = _dac.GetResourceAccessLogs("doc_123");
        foreach (var log in logs)
        {
            Console.WriteLine($"[{log.Timestamp}] {log.Username} - {log.Action} - {log.AccessGranted}");
        }
    }
}
```

### 示例：API访问控制

```csharp
public void APIAccessControl()
{
    var dac = new MongoDbManager();
    
    // 创建API资源
    dac.CreateResource("api_user_management", "用户管理API", ResourceType.API, "system");
    
    // 授予管理员全部权限
    dac.GrantUserPermission("api_user_management", "admin", 
        AccessControlType.Read | AccessControlType.Write | 
        AccessControlType.Execute | AccessControlType.Delete, "system");
    
    // 授予开发者读取和执行权限
    dac.GrantUserPermission("api_user_management", "developer", 
        AccessControlType.Read | AccessControlType.Execute, "system");
    
    // 在API调用时检查权限
    public void CallUserAPI(string username, string action)
    {
        AccessControlType required = action switch
        {
            "GET" => AccessControlType.Read,
            "POST" => AccessControlType.Write,
            "DELETE" => AccessControlType.Delete,
            _ => AccessControlType.Execute
        };
        
        if (dac.CheckPermission("api_user_management", username, required))
        {
            // 允许调用
            dac.LogAccessAttempt(username, "api_user_management", "用户管理API", 
                action, true, $"API调用: {action}");
        }
        else
        {
            // 拒绝访问
            dac.LogAccessAttempt(username, "api_user_management", "用户管理API", 
                action, false, "权限不足");
            throw new UnauthorizedAccessException("无权访问此API");
        }
    }
}
```

---

## 常见问题

### Q1: MongoDB连接失败怎么办？

**A:** 检查以下几点：
1. MongoDB服务是否运行？
   ```powershell
   # Windows
   net start MongoDB
   
   # 检查服务状态
   mongosh
   ```
2. 连接字符串是否正确？检查`mongodb_config.txt`
3. 防火墙是否阻止连接？（默认端口27017）

### Q2: 权限授予失败？

**A:** 确认：
- 请求用户是资源所有者，或
- 请求用户拥有Admin权限

只有满足以上条件之一才能授予权限。

### Q3: 如何实现角色权限？

**A:** 当前版本主要实现用户级权限。角色权限可以扩展：

```csharp
// 在AccessControlEntry中已预留RolePermissions字段
acl.RolePermissions["ProjectManager"] = (int)(AccessControlType.Read | AccessControlType.Write);

// 在CheckPermission中添加角色检查逻辑
```

### Q4: 性能优化建议？

**A:** 
1. ✅ 已创建索引：resourceId、owner、username、timestamp
2. 批量操作时使用BulkWrite
3. 对频繁访问的资源启用缓存
4. 定期清理过期审计日志

### Q5: 如何与现有SQL Server系统集成？

**A:** 
```csharp
// 同时使用两个数据库管理器
var sqlManager = new DatabaseManager();  // SQL Server
var mongoManager = new MongoDbManager();  // MongoDB DAC

// 用户信息存储在SQL Server
var user = sqlManager.GetUser("alice");

// 资源访问控制使用MongoDB
mongoManager.CreateResource("file_001", "文档", ResourceType.File, user.Username);
```

### Q6: 支持权限继承吗？

**A:** ACL中预留了`ParentResourceId`字段，可以实现：

```csharp
// 创建父资源
dac.CreateResource("folder_project", "项目文件夹", ResourceType.File, "alice");

// 创建子资源并设置父资源
var childAcl = new AccessControlEntry
{
    ResourceId = "file_in_folder",
    ResourceName = "项目文档.docx",
    ResourceType = ResourceType.File,
    Owner = "alice",
    ParentResourceId = "folder_project"  // 继承父资源权限
};
```

---

## 技术支持

如有问题，请查看：
1. 系统调试日志（Debug.WriteLine输出）
2. MongoDB日志
3. 审计日志中的错误信息

---

**文档版本**: 1.0  
**最后更新**: 2025-12-19
