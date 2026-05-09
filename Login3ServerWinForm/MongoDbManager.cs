using MongoDB.Bson;
using MongoDB.Bson.Serialization.Attributes;
using MongoDB.Driver;
using System;
using System.Collections.Generic;
using System.Linq;

namespace Login3ServerWinForm
{
    /// <summary>
    /// 用户角色枚举
    /// </summary>
    public enum UserRole
    {
        OrdinaryUser = 0,        // 普通用户
        SecurityAdministrator = 1, // 安全管理员：管理用户、资源、DAC规则、MAC策略、文件管理
        AuditAdministrator = 2,   // 审计管理员：管理审计日志、权限仲裁
        SystemAdministrator = 3   // 系统管理员（全功能）
    }

    /// <summary>
    /// 安全标签（密级）枚举 - 完整的Bell-LaPadula模型
    /// </summary>
    public enum SecurityLabel
    {
        Public = 0,       // 公开 (Unclassified)
        Internal = 1,     // 内部 (Internal)
        C = 2,            // 秘密 (Confidential) 
        S = 3,            // 机密 (Secret)
        TS = 4            // 绝密 (Top Secret)
    }

    /// <summary>
    /// 访问控制类型枚举
    /// </summary>
    public enum AccessControlType
    {
        Read = 1,       // 读取权限
        Write = 2,      // 写入权限
        Execute = 4,    // 执行权限
        Delete = 8,     // 删除权限
        Admin = 16      // 管理权限
    }

    /// <summary>
    /// 资源类型枚举
    /// </summary>
    public enum ResourceType
    {
        File,           // 文件资源
        Database,       // 数据库资源
        API,            // API接口资源
        Feature,        // 功能模块资源
        Report          // 报表资源
    }

    /// <summary>
    /// 访问控制列表（ACL）条目
    /// </summary>
    [BsonIgnoreExtraElements]
    public class AccessControlEntry
    {
        [BsonId]
        [BsonRepresentation(BsonType.ObjectId)]
        public string Id { get; set; } = ObjectId.GenerateNewId().ToString();

        /// <summary>
        /// 资源ID
        /// </summary>
        [BsonElement("resourceId")]
        public string ResourceId { get; set; } = string.Empty;

        /// <summary>
        /// 资源名称
        /// </summary>
        [BsonElement("resourceName")]
        public string ResourceName { get; set; } = string.Empty;

        /// <summary>
        /// 资源类型
        /// </summary>
        [BsonElement("resourceType")]
        public ResourceType ResourceType { get; set; }

        /// <summary>
        /// 资源所有者
        /// </summary>
        [BsonElement("owner")]
        public string Owner { get; set; } = string.Empty;

        /// <summary>
        /// 用户权限列表（用户名 -> 权限）
        /// </summary>
        [BsonElement("userPermissions")]
        public Dictionary<string, int> UserPermissions { get; set; } = new Dictionary<string, int>();

        /// <summary>
        /// 角色权限列表（角色 -> 权限）
        /// </summary>
        [BsonElement("rolePermissions")]
        public Dictionary<string, int> RolePermissions { get; set; } = new Dictionary<string, int>();

        /// <summary>
        /// 创建时间
        /// </summary>
        [BsonElement("createdAt")]
        public DateTime CreatedAt { get; set; } = DateTime.Now;

        /// <summary>
        /// 最后更新时间
        /// </summary>
        [BsonElement("updatedAt")]
        public DateTime UpdatedAt { get; set; } = DateTime.Now;

        /// <summary>
        /// 是否公开（所有人可读）
        /// </summary>
        [BsonElement("isPublic")]
        public bool IsPublic { get; set; } = false;

        /// <summary>
        /// 继承的父资源ID（用于权限继承）
        /// </summary>
        [BsonElement("parentResourceId")]
        public string? ParentResourceId { get; set; }

        /// <summary>
        /// 安全标签（MAC密级）
        /// </summary>
        [BsonElement("securityLabel")]
        public SecurityLabel SecurityLabel { get; set; } = SecurityLabel.Internal;

        /// <summary>
        /// 资源部门分类（Categories/Compartments）
        /// 例如：{"NUC"} 表示该资源属于核能部门
        /// </summary>
        [BsonElement("categories")]
        public HashSet<string> Categories { get; set; } = new HashSet<string>();
    }

    /// <summary>
    /// 访问审计日志
    /// </summary>
    [BsonIgnoreExtraElements]
    public class AccessAuditLog
    {
        [BsonId]
        [BsonRepresentation(BsonType.ObjectId)]
        public string Id { get; set; } = ObjectId.GenerateNewId().ToString();

        [BsonElement("username")]
        public string Username { get; set; } = string.Empty;

        [BsonElement("resourceId")]
        public string ResourceId { get; set; } = string.Empty;

        [BsonElement("resourceName")]
        public string ResourceName { get; set; } = string.Empty;

        [BsonElement("action")]
        public string Action { get; set; } = string.Empty;

        [BsonElement("accessGranted")]
        public bool AccessGranted { get; set; }

        [BsonElement("timestamp")]
        public DateTime Timestamp { get; set; } = DateTime.Now;

        [BsonElement("ipAddress")]
        public string IpAddress { get; set; } = string.Empty;

        [BsonElement("details")]
        public string Details { get; set; } = string.Empty;
    }

    /// <summary>
    /// 用户信息模型 - 完全对应SQL Server Users表结构
    /// </summary>
    [BsonIgnoreExtraElements]
    public class UserInfoMongo
    {
        [BsonId]
        [BsonRepresentation(BsonType.ObjectId)]
        public string Id { get; set; } = ObjectId.GenerateNewId().ToString();

        /// <summary>
        /// 用户名 - 对应SQL: Username NVARCHAR(50) PRIMARY KEY
        /// </summary>
        [BsonElement("username")]
        public string Username { get; set; } = string.Empty;

        /// <summary>
        /// 密码哈希 - 对应SQL: Password NVARCHAR(255)
        /// </summary>
        [BsonElement("password")]
        public string Password { get; set; } = string.Empty;

        /// <summary>
        /// 邮箱 - 对应SQL: Email NVARCHAR(100)
        /// </summary>
        [BsonElement("email")]
        public string Email { get; set; } = string.Empty;

        /// <summary>
        /// 手机号 - 对应SQL: Phone NVARCHAR(20)
        /// </summary>
        [BsonElement("phone")]
        public string Phone { get; set; } = string.Empty;

        /// <summary>
        /// 用户类型 - 对应SQL: UserType INT
        /// 0=普通用户, 1=安全管理员, 2=审计管理员, 3=系统管理员
        /// </summary>
        [BsonElement("user_type")]
        public int UserType { get; set; } = 0;

        /// <summary>
        /// 失败登录次数 - 对应SQL: FailedLoginAttempts INT DEFAULT 0
        /// </summary>
        [BsonElement("failed_login_attempts")]
        public int FailedLoginAttempts { get; set; } = 0;

        /// <summary>
        /// 审批状态 - 对应SQL: ApprovalStatus INT DEFAULT 0
        /// 0=待审核, 1=已批准, 2=已拒绝
        /// </summary>
        [BsonElement("approval_status")]
        public int ApprovalStatus { get; set; } = 0;

        /// <summary>
        /// 密码挑战值N - 对应SQL: PasswordChallengeN INT DEFAULT 1000
        /// </summary>
        [BsonElement("password_challenge_n")]
        public int PasswordChallengeN { get; set; } = 1000;

        /// <summary>
        /// 密码挑战值R - 对应SQL: PasswordChallengeR NVARCHAR(50) DEFAULT ''
        /// </summary>
        [BsonElement("password_challenge_r")]
        public string PasswordChallengeR { get; set; } = string.Empty;

        // ========== 以下是MongoDB扩展字段（SQL表中不存在） ==========

        /// <summary>
        /// 是否管理员（兼容旧版本）
        /// </summary>
        [BsonElement("is_admin")]
        public bool IsAdmin { get; set; } = false;

        /// <summary>
        /// 用户角色枚举（新版本）
        /// </summary>
        [BsonElement("user_role")]
        public UserRole UserRole { get; set; } = UserRole.OrdinaryUser;

        /// <summary>
        /// 是否锁定
        /// </summary>
        [BsonElement("is_locked")]
        public bool IsLocked { get; set; } = false;

        /// <summary>
        /// 锁定时间
        /// </summary>
        [BsonElement("lockout_time")]
        public DateTime? LockoutTime { get; set; }

        /// <summary>
        /// 创建时间
        /// </summary>
        [BsonElement("created_at")]
        public DateTime CreatedAt { get; set; } = DateTime.Now;

        /// <summary>
        /// 最后登录时间
        /// </summary>
        [BsonElement("last_login")]
        public DateTime? LastLogin { get; set; }

        /// <summary>
        /// 用户安全标签（MAC密级）
        /// </summary>
        [BsonElement("security_label")]
        public SecurityLabel SecurityLabel { get; set; } = SecurityLabel.Internal;

        /// <summary>
        /// 用户部门分类（Categories/Compartments）
        /// 例如：{"NUC", "FINANCE"} 表示该用户属于核能部门和财务部门
        /// </summary>
        [BsonElement("categories")]
        public HashSet<string> Categories { get; set; } = new HashSet<string>();
    }

    /// <summary>
    /// 安全问题模型
    /// </summary>
    [BsonIgnoreExtraElements]
    public class SecurityQuestionMongo
    {
        [BsonId]
        [BsonRepresentation(BsonType.ObjectId)]
        public string Id { get; set; } = ObjectId.GenerateNewId().ToString();

        [BsonElement("username")]
        public string Username { get; set; } = string.Empty;

        [BsonElement("question")]
        public string Question { get; set; } = string.Empty;

        [BsonElement("answer_hash")]
        public string AnswerHash { get; set; } = string.Empty;

        [BsonElement("created_at")]
        public DateTime CreatedAt { get; set; } = DateTime.Now;
    }

    /// <summary>
    /// 审计日志模型 - 完全对应SQL Server AuditLogs表结构
    /// </summary>
    [BsonIgnoreExtraElements]
    public class AuditLogMongo
    {
        /// <summary>
        /// 日志ID - 对应SQL: Id INT IDENTITY(1,1) PRIMARY KEY
        /// MongoDB使用ObjectId替代自增ID
        /// </summary>
        [BsonId]
        [BsonRepresentation(BsonType.ObjectId)]
        public string Id { get; set; } = ObjectId.GenerateNewId().ToString();

        /// <summary>
        /// 时间戳 - 对应SQL: Timestamp DATETIME DEFAULT GETDATE()
        /// </summary>
        [BsonElement("timestamp")]
        public DateTime Timestamp { get; set; } = DateTime.Now;

        /// <summary>
        /// 日志类型 - 对应SQL: LogType INT
        /// </summary>
        [BsonElement("log_type")]
        public int LogType { get; set; }

        /// <summary>
        /// 用户名 - 对应SQL: Username NVARCHAR(50)
        /// </summary>
        [BsonElement("username")]
        public string Username { get; set; } = string.Empty;

        /// <summary>
        /// 详细信息 - 对应SQL: Details NVARCHAR(500)
        /// </summary>
        [BsonElement("details")]
        public string Details { get; set; } = string.Empty;

        /// <summary>
        /// IP地址 - 对应SQL: IpAddress NVARCHAR(50)
        /// </summary>
        [BsonElement("ip_address")]
        public string IpAddress { get; set; } = string.Empty;
    }

    /// <summary>
    /// MongoDB数据库管理类 - 自主访问控制（DAC）实现
    /// 数据库结构完全对应SQL Server LoginDB数据库
    /// </summary>
    public class MongoDbManager
    {
        private readonly IMongoClient _client;
        private readonly IMongoDatabase _database;
        private readonly IMongoCollection<AccessControlEntry> _aclCollection;
        private readonly IMongoCollection<AccessAuditLog> _auditCollection;
        private readonly IMongoCollection<UserInfoMongo> _usersCollection;
        private readonly IMongoCollection<SecurityQuestionMongo> _securityQuestionsCollection;
        private readonly IMongoCollection<AuditLogMongo> _auditLogsCollection;  // 新增：对应SQL AuditLogs表
        private bool _isConnected = false;

        /// <summary>
        /// 构造函数
        /// </summary>
        /// <param name="connectionString">MongoDB连接字符串，默认为本地</param>
        /// <param name="databaseName">数据库名称，默认LoginDB_DAC（对应SQL的LoginDB）</param>
        public MongoDbManager(string connectionString = "mongodb://localhost:27017", string databaseName = "LoginDB_DAC")
        {
            try
            {
                _client = new MongoClient(connectionString);
                _database = _client.GetDatabase(databaseName);
                
                // 初始化集合（对应SQL表）
                _aclCollection = _database.GetCollection<AccessControlEntry>("access_control");  // DAC权限控制
                _auditCollection = _database.GetCollection<AccessAuditLog>("access_audit");      // DAC访问审计
                _usersCollection = _database.GetCollection<UserInfoMongo>("users");              // 对应SQL Users表
                _securityQuestionsCollection = _database.GetCollection<SecurityQuestionMongo>("security_questions");
                _auditLogsCollection = _database.GetCollection<AuditLogMongo>("audit_logs");    // 对应SQL AuditLogs表

                System.Diagnostics.Debug.WriteLine($"MongoDB连接成功: {connectionString}, 数据库: {databaseName}");
                _isConnected = true;

                // 创建索引以提高查询性能
                CreateIndexes();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"MongoDB连接失败: {ex.Message}");
                _isConnected = false;
            }
        }

        /// <summary>
        /// 检查连接状态
        /// </summary>
        public bool IsConnected => _isConnected;

        /// <summary>
        /// 创建索引
        /// </summary>
        private void CreateIndexes()
        {
            try
            {
                // ACL集合索引
                var aclIndexKeys = Builders<AccessControlEntry>.IndexKeys
                    .Ascending(x => x.ResourceId)
                    .Ascending(x => x.Owner);
                _aclCollection.Indexes.CreateOne(new CreateIndexModel<AccessControlEntry>(aclIndexKeys));

                // DAC访问审计集合索引
                var auditIndexKeys = Builders<AccessAuditLog>.IndexKeys
                    .Ascending(x => x.Username)
                    .Descending(x => x.Timestamp);
                _auditCollection.Indexes.CreateOne(new CreateIndexModel<AccessAuditLog>(auditIndexKeys));

                // 用户集合索引（用户名唯一，对应SQL PRIMARY KEY）
                var userIndexKeys = Builders<UserInfoMongo>.IndexKeys.Ascending(x => x.Username);
                _usersCollection.Indexes.CreateOne(new CreateIndexModel<UserInfoMongo>(userIndexKeys,
                    new CreateIndexOptions { Unique = true }));

                // 安全问题集合索引
                var questionIndexKeys = Builders<SecurityQuestionMongo>.IndexKeys.Ascending(x => x.Username);
                _securityQuestionsCollection.Indexes.CreateOne(new CreateIndexModel<SecurityQuestionMongo>(questionIndexKeys));

                // 审计日志集合索引（对应SQL AuditLogs表）
                var auditLogIndexKeys = Builders<AuditLogMongo>.IndexKeys
                    .Ascending(x => x.Username)
                    .Descending(x => x.Timestamp);
                _auditLogsCollection.Indexes.CreateOne(new CreateIndexModel<AuditLogMongo>(auditLogIndexKeys));

                System.Diagnostics.Debug.WriteLine("MongoDB索引创建成功");
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"创建索引失败: {ex.Message}");
            }
        }

        #region 资源管理

        /// <summary>
        /// 创建资源并设置ACL
        /// </summary>
        public bool CreateResource(string resourceId, string resourceName, ResourceType resourceType, string owner)
        {
            try
            {
                var acl = new AccessControlEntry
                {
                    ResourceId = resourceId,
                    ResourceName = resourceName,
                    ResourceType = resourceType,
                    Owner = owner,
                    CreatedAt = DateTime.Now,
                    UpdatedAt = DateTime.Now
                };

                // 所有者默认拥有所有权限
                acl.UserPermissions[owner] = (int)(AccessControlType.Read | AccessControlType.Write | 
                                                   AccessControlType.Execute | AccessControlType.Delete | 
                                                   AccessControlType.Admin);

                _aclCollection.InsertOne(acl);
                System.Diagnostics.Debug.WriteLine($"资源创建成功: {resourceName} (ID: {resourceId}), 所有者: {owner}");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"创建资源失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 删除资源及其ACL
        /// </summary>
        public bool DeleteResource(string resourceId, string requestUser)
        {
            try
            {
                // 检查是否有删除权限
                if (!CheckPermission(resourceId, requestUser, AccessControlType.Delete))
                {
                    LogAccessAttempt(requestUser, resourceId, "", "DELETE_RESOURCE", false, "权限不足");
                    return false;
                }

                var result = _aclCollection.DeleteOne(x => x.ResourceId == resourceId);
                if (result.DeletedCount > 0)
                {
                    LogAccessAttempt(requestUser, resourceId, "", "DELETE_RESOURCE", true, "资源已删除");
                    return true;
                }
                return false;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"删除资源失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取资源的ACL信息
        /// </summary>
        public AccessControlEntry? GetResourceACL(string resourceId)
        {
            try
            {
                return _aclCollection.Find(x => x.ResourceId == resourceId).FirstOrDefault();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取ACL失败: {ex.Message}");
                return null;
            }
        }

        /// <summary>
        /// 获取用户拥有的所有资源
        /// </summary>
        public List<AccessControlEntry> GetUserOwnedResources(string username)
        {
            try
            {
                return _aclCollection.Find(x => x.Owner == username).ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取用户资源失败: {ex.Message}");
                return new List<AccessControlEntry>();
            }
        }

        /// <summary>
        /// 获取用户可访问的所有资源
        /// </summary>
        public List<AccessControlEntry> GetUserAccessibleResources(string username, AccessControlType minPermission)
        {
            try
            {
                var allResources = _aclCollection.Find(_ => true).ToList();
                return allResources.Where(acl => CheckPermission(acl, username, minPermission)).ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取可访问资源失败: {ex.Message}");
                return new List<AccessControlEntry>();
            }
        }

        #endregion

        #region 权限管理

        /// <summary>
        /// 授予用户权限（自主访问控制核心功能）
        /// </summary>
        public bool GrantUserPermission(string resourceId, string targetUser, AccessControlType permission, string requestUser)
        {
            try
            {
                var acl = GetResourceACL(resourceId);
                if (acl == null)
                {
                    System.Diagnostics.Debug.WriteLine($"资源不存在: {resourceId}");
                    return false;
                }

                // 检查请求用户是否有管理权限或是所有者
                if (acl.Owner != requestUser && !CheckPermission(acl, requestUser, AccessControlType.Admin))
                {
                    LogAccessAttempt(requestUser, resourceId, acl.ResourceName, "GRANT_PERMISSION", false, "权限不足");
                    System.Diagnostics.Debug.WriteLine($"用户 {requestUser} 无权授予权限");
                    return false;
                }

                // 更新用户权限
                if (acl.UserPermissions.ContainsKey(targetUser))
                {
                    acl.UserPermissions[targetUser] |= (int)permission;
                }
                else
                {
                    acl.UserPermissions[targetUser] = (int)permission;
                }

                acl.UpdatedAt = DateTime.Now;

                var filter = Builders<AccessControlEntry>.Filter.Eq(x => x.ResourceId, resourceId);
                var update = Builders<AccessControlEntry>.Update
                    .Set(x => x.UserPermissions, acl.UserPermissions)
                    .Set(x => x.UpdatedAt, acl.UpdatedAt);

                _aclCollection.UpdateOne(filter, update);

                LogAccessAttempt(requestUser, resourceId, acl.ResourceName, "GRANT_PERMISSION", 
                    true, $"授予 {targetUser} {permission} 权限");

                System.Diagnostics.Debug.WriteLine($"权限授予成功: {targetUser} -> {permission} on {resourceId}");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"授予权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 撤销用户权限
        /// </summary>
        public bool RevokeUserPermission(string resourceId, string targetUser, AccessControlType permission, string requestUser)
        {
            try
            {
                var acl = GetResourceACL(resourceId);
                if (acl == null) return false;

                // 检查请求用户是否有管理权限或是所有者
                if (acl.Owner != requestUser && !CheckPermission(acl, requestUser, AccessControlType.Admin))
                {
                    LogAccessAttempt(requestUser, resourceId, acl.ResourceName, "REVOKE_PERMISSION", false, "权限不足");
                    return false;
                }

                // 不能撤销所有者的权限
                if (targetUser == acl.Owner)
                {
                    System.Diagnostics.Debug.WriteLine("不能撤销所有者的权限");
                    return false;
                }

                // 更新用户权限
                if (acl.UserPermissions.ContainsKey(targetUser))
                {
                    acl.UserPermissions[targetUser] &= ~(int)permission;
                    if (acl.UserPermissions[targetUser] == 0)
                    {
                        acl.UserPermissions.Remove(targetUser);
                    }
                }

                acl.UpdatedAt = DateTime.Now;

                var filter = Builders<AccessControlEntry>.Filter.Eq(x => x.ResourceId, resourceId);
                var update = Builders<AccessControlEntry>.Update
                    .Set(x => x.UserPermissions, acl.UserPermissions)
                    .Set(x => x.UpdatedAt, acl.UpdatedAt);

                _aclCollection.UpdateOne(filter, update);

                LogAccessAttempt(requestUser, resourceId, acl.ResourceName, "REVOKE_PERMISSION", 
                    true, $"撤销 {targetUser} {permission} 权限");

                System.Diagnostics.Debug.WriteLine($"权限撤销成功: {targetUser} <- {permission} on {resourceId}");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"撤销权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查用户是否拥有指定权限
        /// </summary>
        public bool CheckPermission(string resourceId, string username, AccessControlType permission)
        {
            var acl = GetResourceACL(resourceId);
            if (acl == null) return false;

            return CheckPermission(acl, username, permission);
        }

        /// <summary>
        /// 检查用户权限（内部方法）
        /// </summary>
        private bool CheckPermission(AccessControlEntry acl, string username, AccessControlType permission)
        {
            // 所有者拥有所有权限
            if (acl.Owner == username)
                return true;

            // 公开资源的读取权限
            if (acl.IsPublic && permission == AccessControlType.Read)
                return true;

            // 检查用户直接权限
            if (acl.UserPermissions.TryGetValue(username, out int userPerms))
            {
                if ((userPerms & (int)permission) != 0)
                    return true;
            }

            // TODO: 可以扩展角色权限检查
            // if (acl.RolePermissions.TryGetValue(userRole, out int rolePerms))
            // {
            //     if ((rolePerms & (int)permission) != 0)
            //         return true;
            // }

            return false;
        }

        /// <summary>
        /// 转移资源所有权
        /// </summary>
        public bool TransferOwnership(string resourceId, string newOwner, string requestUser)
        {
            try
            {
                var acl = GetResourceACL(resourceId);
                if (acl == null) return false;

                // 只有所有者可以转移所有权
                if (acl.Owner != requestUser)
                {
                    LogAccessAttempt(requestUser, resourceId, acl.ResourceName, "TRANSFER_OWNERSHIP", 
                        false, "只有所有者可以转移所有权");
                    return false;
                }

                var filter = Builders<AccessControlEntry>.Filter.Eq(x => x.ResourceId, resourceId);
                var update = Builders<AccessControlEntry>.Update
                    .Set(x => x.Owner, newOwner)
                    .Set(x => x.UpdatedAt, DateTime.Now);

                _aclCollection.UpdateOne(filter, update);

                // 给新所有者授予所有权限
                GrantUserPermission(resourceId, newOwner, 
                    AccessControlType.Read | AccessControlType.Write | AccessControlType.Execute | 
                    AccessControlType.Delete | AccessControlType.Admin, requestUser);

                LogAccessAttempt(requestUser, resourceId, acl.ResourceName, "TRANSFER_OWNERSHIP", 
                    true, $"所有权转移给 {newOwner}");

                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"转移所有权失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 设置资源为公开
        /// </summary>
        public bool SetResourcePublic(string resourceId, bool isPublic, string requestUser)
        {
            try
            {
                var acl = GetResourceACL(resourceId);
                if (acl == null) return false;

                // 只有所有者或管理员可以设置
                if (acl.Owner != requestUser && !CheckPermission(acl, requestUser, AccessControlType.Admin))
                {
                    return false;
                }

                var filter = Builders<AccessControlEntry>.Filter.Eq(x => x.ResourceId, resourceId);
                var update = Builders<AccessControlEntry>.Update
                    .Set(x => x.IsPublic, isPublic)
                    .Set(x => x.UpdatedAt, DateTime.Now);

                _aclCollection.UpdateOne(filter, update);

                LogAccessAttempt(requestUser, resourceId, acl.ResourceName, "SET_PUBLIC", 
                    true, $"设置公开状态为 {isPublic}");

                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"设置公开状态失败: {ex.Message}");
                return false;
            }
        }

        #endregion

        #region 审计日志

        /// <summary>
        /// 记录访问尝试
        /// </summary>
        public void LogAccessAttempt(string username, string resourceId, string resourceName, 
            string action, bool granted, string details = "", string ipAddress = "")
        {
            try
            {
                var log = new AccessAuditLog
                {
                    Username = username,
                    ResourceId = resourceId,
                    ResourceName = resourceName,
                    Action = action,
                    AccessGranted = granted,
                    Timestamp = DateTime.Now,
                    IpAddress = ipAddress,
                    Details = details
                };

                _auditCollection.InsertOne(log);
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"记录审计日志失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 获取用户的访问日志
        /// </summary>
        public List<AccessAuditLog> GetUserAccessLogs(string username, int limit = 100)
        {
            try
            {
                return _auditCollection.Find(x => x.Username == username)
                    .SortByDescending(x => x.Timestamp)
                    .Limit(limit)
                    .ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取访问日志失败: {ex.Message}");
                return new List<AccessAuditLog>();
            }
        }

        /// <summary>
        /// 获取资源的访问日志
        /// </summary>
        public List<AccessAuditLog> GetResourceAccessLogs(string resourceId, int limit = 100)
        {
            try
            {
                return _auditCollection.Find(x => x.ResourceId == resourceId)
                    .SortByDescending(x => x.Timestamp)
                    .Limit(limit)
                    .ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取资源访问日志失败: {ex.Message}");
                return new List<AccessAuditLog>();
            }
        }

        /// <summary>
        /// 获取所有访问日志
        /// </summary>
        public List<AccessAuditLog> GetAllAccessLogs(DateTime? startTime = null, DateTime? endTime = null, int limit = 1000)
        {
            try
            {
                var filter = Builders<AccessAuditLog>.Filter.Empty;

                if (startTime.HasValue)
                {
                    filter &= Builders<AccessAuditLog>.Filter.Gte(x => x.Timestamp, startTime.Value);
                }

                if (endTime.HasValue)
                {
                    filter &= Builders<AccessAuditLog>.Filter.Lte(x => x.Timestamp, endTime.Value);
                }

                return _auditCollection.Find(filter)
                    .SortByDescending(x => x.Timestamp)
                    .Limit(limit)
                    .ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取所有访问日志失败: {ex.Message}");
                return new List<AccessAuditLog>();
            }
        }

        #endregion

        #region 用户管理

        /// <summary>
        /// 创建用户
        /// </summary>
        public bool CreateUser(string username, string passwordHash, string email = "", string phoneNumber = "", bool isAdmin = false)
        {
            try
            {
                var user = new UserInfoMongo
                {
                    Username = username,
                    Password = passwordHash,
                    Email = email,
                    Phone = phoneNumber,  // 修正：使用Phone字段
                    IsAdmin = isAdmin,
                    CreatedAt = DateTime.Now,
                    // 设置默认值（对应SQL表默认值）
                    UserType = 0,
                    FailedLoginAttempts = 0,
                    ApprovalStatus = 0,
                    PasswordChallengeN = 1000,
                    PasswordChallengeR = ""
                };

                _usersCollection.InsertOne(user);
                System.Diagnostics.Debug.WriteLine($"[用户管理] 用户创建成功: {username}");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户管理] 创建用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取用户信息
        /// </summary>
        public UserInfoMongo GetUser(string username)
        {
            try
            {
                return _usersCollection.Find(x => x.Username == username).FirstOrDefault();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户管理] 获取用户失败: {ex.Message}");
                return null;
            }
        }

        /// <summary>
        /// 更新用户信息
        /// </summary>
        public bool UpdateUser(string username, UserInfoMongo updatedUser)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var result = _usersCollection.ReplaceOne(filter, updatedUser);
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户管理] 更新用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 删除用户
        /// </summary>
        public bool DeleteUser(string username)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var result = _usersCollection.DeleteOne(filter);
                
                // 同时删除安全问题
                _securityQuestionsCollection.DeleteMany(x => x.Username == username);
                
                return result.DeletedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户管理] 删除用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取所有用户
        /// </summary>
        public List<UserInfoMongo> GetAllUsers()
        {
            try
            {
                return _usersCollection.Find(_ => true).ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户管理] 获取所有用户失败: {ex.Message}");
                return new List<UserInfoMongo>();
            }
        }

        /// <summary>
        /// 保存安全问题
        /// </summary>
        public bool SaveSecurityQuestion(string username, string question, string answerHash)
        {
            try
            {
                var securityQuestion = new SecurityQuestionMongo
                {
                    Username = username,
                    Question = question,
                    AnswerHash = answerHash,
                    CreatedAt = DateTime.Now
                };

                _securityQuestionsCollection.InsertOne(securityQuestion);
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[安全问题] 保存失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取用户的安全问题
        /// </summary>
        public List<SecurityQuestionMongo> GetSecurityQuestions(string username)
        {
            try
            {
                return _securityQuestionsCollection.Find(x => x.Username == username).ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[安全问题] 获取失败: {ex.Message}");
                return new List<SecurityQuestionMongo>();
            }
        }

        #endregion

        #region 用户检查与验证功能（对应SQL DatabaseManager）

        /// <summary>
        /// 检查用户名是否存在 - 对应SQL: IsUsernameExists
        /// </summary>
        public bool IsUsernameExists(string username)
        {
            try
            {
                var count = _usersCollection.CountDocuments(x => x.Username == username);
                return count > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户检查] 检查用户名存在性失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查邮箱是否存在 - 对应SQL: IsEmailExists
        /// </summary>
        public bool IsEmailExists(string email)
        {
            try
            {
                var count = _usersCollection.CountDocuments(x => x.Email == email);
                return count > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户检查] 检查邮箱存在性失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查手机号是否存在 - 对应SQL: IsPhoneExists
        /// </summary>
        public bool IsPhoneExists(string phone)
        {
            try
            {
                var count = _usersCollection.CountDocuments(x => x.Phone == phone);
                return count > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户检查] 检查手机号存在性失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查注册信息是否有效 - 对应SQL: CheckRegisterInfo
        /// </summary>
        public string CheckRegisterInfo(string username, string email, string phone)
        {
            try
            {
                // 检查各项是否存在
                bool usernameExists = IsUsernameExists(username);
                bool emailExists = IsEmailExists(email);
                bool phoneExists = IsPhoneExists(phone);

                // 如果用户名、邮箱、手机号都可用，返回VALID
                if (!usernameExists && !emailExists && !phoneExists)
                {
                    return "VALID";
                }

                // 构建错误信息
                var errors = new List<string>();
                if (usernameExists)
                    errors.Add("username");
                if (emailExists)
                    errors.Add("email");
                if (phoneExists)
                    errors.Add("phone");

                return "INVALID|" + string.Join("|", errors);
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户检查] 检查注册信息失败: {ex.Message}");
                return "ERROR|Database error";
            }
        }

        #endregion

        #region 挑战值管理功能（对应SQL DatabaseManager）

        /// <summary>
        /// 获取用户挑战值 - 对应SQL: GetUserChallenge
        /// </summary>
        public UserInfoMongo GetUserChallenge(string username)
        {
            try
            {
                return _usersCollection.Find(x => x.Username == username).FirstOrDefault();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[挑战值管理] 获取用户挑战值失败: {ex.Message}");
                return null;
            }
        }

        /// <summary>
        /// 使用挑战值注册用户 - 对应SQL: RegisterUserWithChallenge
        /// </summary>
        public bool RegisterUserWithChallenge(string username, string email, string phone, string hash, int n, string r)
        {
            try
            {
                var user = new UserInfoMongo
                {
                    Username = username,
                    Password = hash,
                    Email = email,
                    Phone = phone ?? string.Empty,
                    UserType = 0,  // 普通用户
                    ApprovalStatus = 0,  // 待审核
                    FailedLoginAttempts = 0,
                    PasswordChallengeN = n,
                    PasswordChallengeR = r,
                    CreatedAt = DateTime.Now
                };

                _usersCollection.InsertOne(user);
                
                System.Diagnostics.Debug.WriteLine("========================================");
                System.Diagnostics.Debug.WriteLine($"[注册] 用户: {username}");
                System.Diagnostics.Debug.WriteLine($"[注册] 存储的哈希: {hash}");
                System.Diagnostics.Debug.WriteLine($"[注册] N值: {n}");
                System.Diagnostics.Debug.WriteLine($"[注册] R值: {r}");
                System.Diagnostics.Debug.WriteLine("========================================");
                
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[注册] 注册用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 更新用户挑战值 - 对应SQL: UpdateUserChallenge
        /// </summary>
        public bool UpdateUserChallenge(string username, string hash, int n, string r)
        {
            try
            {
                System.Diagnostics.Debug.WriteLine("========================================");
                System.Diagnostics.Debug.WriteLine($"[UpdateUserChallenge] 用户: {username}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 N = {n}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 R = {r}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 Hash = {hash}");

                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update
                    .Set(x => x.Password, hash)
                    .Set(x => x.PasswordChallengeN, n)
                    .Set(x => x.PasswordChallengeR, r);
                
                var result = _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"影响行数: {result.ModifiedCount}");

                if (result.ModifiedCount > 0)
                {
                    // 验证更新后的值
                    var updatedUser = GetUserChallenge(username);
                    if (updatedUser != null)
                    {
                        System.Diagnostics.Debug.WriteLine($"[更新后] 实际N值 = {updatedUser.PasswordChallengeN}");
                        System.Diagnostics.Debug.WriteLine($"[更新后] 实际R值 = {updatedUser.PasswordChallengeR}");
                        System.Diagnostics.Debug.WriteLine($"[更新后] 实际Password = {updatedUser.Password}");
                    }
                    System.Diagnostics.Debug.WriteLine("========================================");
                    return true;
                }
                
                System.Diagnostics.Debug.WriteLine("[错误] 没有行被更新 - 用户不存在");
                System.Diagnostics.Debug.WriteLine("========================================");
                return false;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[异常] 更新挑战值失败: {ex.Message}");
                System.Diagnostics.Debug.WriteLine("========================================");
                return false;
            }
        }

        #endregion

        #region 密码与登录管理功能（对应SQL DatabaseManager）

        /// <summary>
        /// 验证登录 - 对应SQL: ValidateLogin
        /// </summary>
        public bool ValidateLogin(string username, string password)
        {
            try
            {
                var user = GetUser(username);
                if (user == null || user.Password != password || user.ApprovalStatus != 1)  // 1=APPROVED
                {
                    // 记录失败登录尝试
                    RecordFailedLogin(username);
                    return false;
                }

                // 重置失败尝试次数
                ResetFailedAttempts(username);
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[登录验证] 验证登录失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 更新用户密码 - 对应SQL: UpdatePassword
        /// </summary>
        public bool UpdatePassword(string username, string newPassword)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Set(x => x.Password, newPassword);
                var result = _usersCollection.UpdateOne(filter, update);

                if (result.ModifiedCount > 0)
                {
                    System.Diagnostics.Debug.WriteLine($"[密码管理] 密码更新成功: {username}");
                    return true;
                }
                else
                {
                    System.Diagnostics.Debug.WriteLine($"[密码管理] 密码更新失败 - 用户不存在: {username}");
                    return false;
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[密码管理] 更新密码失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 更新密码并重置挑战值 - 对应SQL: UpdatePasswordAndResetChallenge
        /// </summary>
        public bool UpdatePasswordAndResetChallenge(string username, string newPassword, string newChallengeR, int newChallengeN = 1000)
        {
            try
            {
                System.Diagnostics.Debug.WriteLine("========================================");
                System.Diagnostics.Debug.WriteLine($"[UpdatePasswordAndResetChallenge] 用户: {username}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 N = {newChallengeN}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 R = {newChallengeR}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 Password = {newPassword}");

                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update
                    .Set(x => x.Password, newPassword)
                    .Set(x => x.PasswordChallengeN, newChallengeN)
                    .Set(x => x.PasswordChallengeR, newChallengeR);
                
                var result = _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"影响行数: {result.ModifiedCount}");

                if (result.ModifiedCount > 0)
                {
                    // 验证更新后的值
                    var updatedUser = GetUserChallenge(username);
                    if (updatedUser != null)
                    {
                        System.Diagnostics.Debug.WriteLine($"[更新后] 实际N值 = {updatedUser.PasswordChallengeN}");
                        System.Diagnostics.Debug.WriteLine($"[更新后] 实际R值 = {updatedUser.PasswordChallengeR}");
                        System.Diagnostics.Debug.WriteLine($"[更新后] 实际Password = {updatedUser.Password}");
                        
                        if (updatedUser.PasswordChallengeN != newChallengeN)
                        {
                            System.Diagnostics.Debug.WriteLine($"[警告] N值不匹配！期望={newChallengeN}, 实际={updatedUser.PasswordChallengeN}");
                        }
                        if (updatedUser.PasswordChallengeR != newChallengeR)
                        {
                            System.Diagnostics.Debug.WriteLine($"[警告] R值不匹配！期望={newChallengeR}, 实际={updatedUser.PasswordChallengeR}");
                        }
                    }
                    System.Diagnostics.Debug.WriteLine("========================================");
                    return true;
                }
                else
                {
                    System.Diagnostics.Debug.WriteLine("[错误] 没有行被更新 - 用户不存在");
                    System.Diagnostics.Debug.WriteLine("========================================");
                    return false;
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[异常] 更新密码和重置挑战值失败: {ex.Message}");
                System.Diagnostics.Debug.WriteLine($"[异常] 堆栈跟踪: {ex.StackTrace}");
                System.Diagnostics.Debug.WriteLine("========================================");
                return false;
            }
        }

        /// <summary>
        /// 记录失败登录 - 对应SQL: RecordFailedLogin
        /// </summary>
        public void RecordFailedLogin(string username)
        {
            try
            {
                var user = GetUser(username);
                if (user == null) return;

                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Inc(x => x.FailedLoginAttempts, 1);
                _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[登录管理] 记录失败登录: {username}");
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[登录管理] 记录失败登录失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 重置失败尝试次数 - 对应SQL: ResetFailedAttempts
        /// </summary>
        public bool ResetFailedAttempts(string username)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Set(x => x.FailedLoginAttempts, 0);
                var result = _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[登录管理] 重置失败尝试次数: {username}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[登录管理] ResetFailedAttempts error: {ex.Message}");
                return false;
            }
        }

        #endregion

        #region 用户审批功能（对应SQL DatabaseManager）

        /// <summary>
        /// 批准用户 - 对应SQL: ApproveUser
        /// </summary>
        public bool ApproveUser(string username)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Set(x => x.ApprovalStatus, 1);  // 1=APPROVED
                var result = _usersCollection.UpdateOne(filter, update);
                
                if (result.ModifiedCount > 0)
                {
                    System.Diagnostics.Debug.WriteLine($"[用户审批] 批准用户: {username}");
                    return true;
                }
                return false;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户审批] 批准用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 拒绝用户 - 对应SQL: RejectUser
        /// </summary>
        public bool RejectUser(string username)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Set(x => x.ApprovalStatus, 2);  // 2=REJECTED
                var result = _usersCollection.UpdateOne(filter, update);
                
                if (result.ModifiedCount > 0)
                {
                    System.Diagnostics.Debug.WriteLine($"[用户审批] 拒绝用户: {username}");
                    return true;
                }
                return false;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户审批] 拒绝用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取待审核用户列表 - 对应SQL: GetPendingApprovalUsers
        /// </summary>
        public List<UserInfoMongo> GetPendingApprovalUsers()
        {
            try
            {
                return _usersCollection.Find(x => x.ApprovalStatus == 0)  // 0=PENDING
                    .SortBy(x => x.Username)
                    .ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[用户审批] 获取待审核用户失败: {ex.Message}");
                return new List<UserInfoMongo>();
            }
        }

        #endregion

        #region 审计日志功能（对应SQL AuditLogs表）

        /// <summary>
        /// 记录审计事件 - 对应SQL: LogAuditEvent
        /// </summary>
        public void LogAuditEvent(int logType, string username, string details, string ipAddress = "")
        {
            try
            {
                var auditLog = new AuditLogMongo
                {
                    Timestamp = DateTime.Now,
                    LogType = logType,
                    Username = username,
                    Details = details,
                    IpAddress = ipAddress
                };

                _auditLogsCollection.InsertOne(auditLog);
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[审计日志] 记录审计事件失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 获取审计日志 - 对应SQL: GetAuditLogs
        /// </summary>
        public List<AuditLogMongo> GetAuditLogs(DateTime? startTime = null, DateTime? endTime = null, int limit = 1000)
        {
            try
            {
                var filter = Builders<AuditLogMongo>.Filter.Empty;

                if (startTime.HasValue)
                {
                    filter &= Builders<AuditLogMongo>.Filter.Gte(x => x.Timestamp, startTime.Value);
                }

                if (endTime.HasValue)
                {
                    filter &= Builders<AuditLogMongo>.Filter.Lte(x => x.Timestamp, endTime.Value);
                }

                return _auditLogsCollection.Find(filter)
                    .SortByDescending(x => x.Timestamp)
                    .Limit(limit)
                    .ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[审计日志] 获取审计日志失败: {ex.Message}");
                return new List<AuditLogMongo>();
            }
        }

        #endregion

        #region 状态查询功能（对应SQL DatabaseManager）

        /// <summary>
        /// 获取数据库状态信息 - 对应SQL: GetDatabaseStatus
        /// </summary>
        public string GetDatabaseStatus()
        {
            try
            {
                var users = GetAllUsers();
                var pendingUsers = GetPendingApprovalUsers();

                return $@"数据库状态信息:
连接状态: {(IsConnected ? "已连接" : "未连接")}
数据库: LoginDB_DAC (MongoDB)
用户总数: {users.Count}
待审核用户: {pendingUsers.Count}
认证方式: MongoDB连接";
            }
            catch (Exception ex)
            {
                return $"获取数据库状态失败: {ex.Message}";
            }
        }

        #endregion

        #region 安全问题管理

        /// <summary>
        /// 设置用户安全标签（仅安全管理员可用）
        /// </summary>
        public bool SetUserSecurityLabel(string username, SecurityLabel securityLabel, string operatorUser = null)
        {
            try
            {
                // 如果指定了操作者，检查是否是安全管理员
                if (!string.IsNullOrEmpty(operatorUser) && !CanManageMACPolicy(operatorUser))
                {
                    System.Diagnostics.Debug.WriteLine($"[MAC] 用户 {operatorUser} 没有权限设置安全标签（需要安全管理员角色）");
                    return false;
                }

                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Set(x => x.SecurityLabel, securityLabel);
                var result = _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[MAC] 设置用户 {username} 密级为 {securityLabel}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[MAC] 设置用户密级失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 设置资源安全标签（仅所有者或安全管理员可用）
        /// </summary>
        public bool SetResourceSecurityLabel(string resourceId, SecurityLabel securityLabel, string operatorUser = null)
        {
            try
            {
                var resource = GetResourceACL(resourceId);
                if (resource == null)
                {
                    System.Diagnostics.Debug.WriteLine($"[MAC] 资源 {resourceId} 不存在");
                    return false;
                }

                // 检查权限：必须是所有者或安全管理员
                if (!string.IsNullOrEmpty(operatorUser))
                {
                    bool isOwner = resource.Owner == operatorUser;
                    bool isSecurityAdmin = CanManageMACPolicy(operatorUser);

                    if (!isOwner && !isSecurityAdmin)
                    {
                        System.Diagnostics.Debug.WriteLine(
                            $"[MAC] 用户 {operatorUser} 没有权限设置资源密级（需要所有者或安全管理员）");
                        return false;
                    }
                }

                var filter = Builders<AccessControlEntry>.Filter.Eq(x => x.ResourceId, resourceId);
                var update = Builders<AccessControlEntry>.Update.Set(x => x.SecurityLabel, securityLabel);
                var result = _aclCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[MAC] 设置资源 {resourceId} 密级为 {securityLabel}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[MAC] 设置资源密级失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查MAC访问权限（Bell-LaPadula模型）- 完整版本包含部门分类
        /// </summary>
        /// <param name="userLabel">用户密级</param>
        /// <param name="userCategories">用户部门分类</param>
        /// <param name="resourceLabel">资源密级</param>
        /// <param name="resourceCategories">资源部门分类</param>
        /// <param name="isRead">是否是读操作</param>
        /// <returns>是否允许访问</returns>
        public bool CheckMACPermission(SecurityLabel userLabel, HashSet<string> userCategories,
                                        SecurityLabel resourceLabel, HashSet<string> resourceCategories, 
                                        bool isRead)
        {
            if (isRead)
            {
                // Bell-LaPadula Simple Security Property（不读上）
                // 1. 密级检查：用户不能读取高于自己密级的资源
                if (userLabel < resourceLabel)
                {
                    System.Diagnostics.Debug.WriteLine(
                        $"[MAC读取拒绝] 密级不足: 用户({userLabel}) < 资源({resourceLabel})");
                    return false;
                }

                // 2. 部门分类检查：资源的分类必须是用户分类的子集
                // 资源Categories ⊆ 用户Categories
                if (resourceCategories != null && resourceCategories.Count > 0)
                {
                    if (userCategories == null || !resourceCategories.IsSubsetOf(userCategories))
                    {
                        System.Diagnostics.Debug.WriteLine(
                            $"[MAC读取拒绝] 部门分类不匹配: 资源{{{string.Join(",", resourceCategories)}}} 不是用户{{{string.Join(",", userCategories ?? new HashSet<string>())}}}的子集");
                        return false;
                    }
                }

                System.Diagnostics.Debug.WriteLine(
                    $"[MAC读取允许] 用户({userLabel}, {{{string.Join(",", userCategories ?? new HashSet<string>())}}}) -> 资源({resourceLabel}, {{{string.Join(",", resourceCategories ?? new HashSet<string>())}}})");
                return true;
            }
            else
            {
                // Bell-LaPadula *-Property（不写下）
                // 1. 密级检查：用户不能写入低于自己密级的资源
                if (resourceLabel < userLabel)
                {
                    System.Diagnostics.Debug.WriteLine(
                        $"[MAC写入拒绝] 写下拒绝: 资源({resourceLabel}) < 用户({userLabel})");
                    return false;
                }

                // 2. 部门分类检查：资源的分类必须包含用户的所有分类
                // 用户Categories ⊆ 资源Categories
                if (userCategories != null && userCategories.Count > 0)
                {
                    if (resourceCategories == null || !userCategories.IsSubsetOf(resourceCategories))
                    {
                        System.Diagnostics.Debug.WriteLine(
                            $"[MAC写入拒绝] 部门分类不匹配: 用户{{{string.Join(",", userCategories)}}} 不是资源{{{string.Join(",", resourceCategories ?? new HashSet<string>())}}}的子集");
                        return false;
                    }
                }

                System.Diagnostics.Debug.WriteLine(
                    $"[MAC写入允许] 用户({userLabel}, {{{string.Join(",", userCategories ?? new HashSet<string>())}}}) -> 资源({resourceLabel}, {{{string.Join(",", resourceCategories ?? new HashSet<string>())}}})");
                return true;
            }
        }

        /// <summary>
        /// 综合检查MAC+DAC权限
        /// </summary>
        public bool CheckMACAndDACPermission(string username, string resourceId, AccessControlType dacPermission, bool isRead)
        {
            try
            {
                // 1. 获取资源密级
                var resource = GetResourceACL(resourceId);
                if (resource == null)
                {
                    System.Diagnostics.Debug.WriteLine($"[MAC+DAC] 资源 {resourceId} 不存在");
                    return false;
                }

                // 2. 获取用户密级和部门分类
                var user = GetUser(username);
                SecurityLabel userLabel;
                HashSet<string> userCategories;
                
                if (user == null)
                {
                    // 用户不在MongoDB中（只在SQL Server中），使用默认密级
                    userLabel = SecurityLabel.Internal; // 默认内部密级
                    userCategories = new HashSet<string>(); // 无部门分类
                    System.Diagnostics.Debug.WriteLine(
                        $"[MAC+DAC] 用户 {username} 不在MongoDB中，使用默认密级: {userLabel}");
                }
                else
                {
                    userLabel = user.SecurityLabel;
                    userCategories = user.Categories ?? new HashSet<string>();
                }

                // 3. 检查MAC权限（包含密级和部门分类）
                bool macAllowed = CheckMACPermission(userLabel, userCategories, 
                                                      resource.SecurityLabel, resource.Categories ?? new HashSet<string>(), 
                                                      isRead);
                if (!macAllowed)
                {
                    LogAccessAttempt(username, resourceId, resource.ResourceName,
                        isRead ? "READ" : "WRITE", false, 
                        $"MAC拒绝: 用户({userLabel}, {{{string.Join(",", userCategories)}}}), 资源({resource.SecurityLabel}, {{{string.Join(",", resource.Categories ?? new HashSet<string>())}}})");
                    return false;
                }

                // 4. 检查DAC权限
                bool dacAllowed = CheckPermission(resource, username, dacPermission);
                if (!dacAllowed)
                {
                    LogAccessAttempt(username, resourceId, resource.ResourceName,
                        isRead ? "READ" : "WRITE", false, 
                        $"DAC拒绝: 缺少 {dacPermission} 权限");
                    return false;
                }

                // 5. MAC+DAC都通过
                System.Diagnostics.Debug.WriteLine(
                    $"[MAC+DAC] 允许访问: {username} -> {resource.ResourceName} (密级: {userLabel}->{resource.SecurityLabel}, 分类: {{{string.Join(",", userCategories)}}}->{{{string.Join(",", resource.Categories ?? new HashSet<string>())}}})");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[MAC+DAC] 检查失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取安全标签描述
        /// </summary>
        public static string GetSecurityLabelDescription(SecurityLabel label)
        {
            return label switch
            {
                SecurityLabel.Public => "公开 (Unclassified)",
                SecurityLabel.Internal => "内部 (Internal)",
                SecurityLabel.C => "秘密 (Confidential)",
                SecurityLabel.S => "机密 (Secret)",
                SecurityLabel.TS => "绝密 (Top Secret)",
                _ => "未知"
            };
        }

        #endregion

        #region 角色权限管理

        /// <summary>
        /// 设置用户角色
        /// </summary>
        public bool SetUserRole(string username, UserRole role)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Set(x => x.UserRole, role);
                var result = _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[角色管理] 设置用户 {username} 角色为 {GetRoleDescription(role)}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[角色管理] 设置用户角色失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查用户是否有指定角色
        /// </summary>
        public bool HasRole(string username, UserRole requiredRole)
        {
            try
            {
                var user = GetUser(username);
                if (user == null)
                    return false;
                
                return user.UserRole == requiredRole;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[角色管理] 检查角色失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查用户是否是系统管理员
        /// </summary>
        public bool IsSystemAdministrator(string username)
        {
            return HasRole(username, UserRole.SystemAdministrator);
        }

        /// <summary>
        /// 检查用户是否是安全管理员
        /// </summary>
        public bool IsSecurityAdministrator(string username)
        {
            return HasRole(username, UserRole.SecurityAdministrator);
        }

        /// <summary>
        /// 检查用户是否有管理员权限（系统管理员或安全管理员）
        /// </summary>
        public bool IsAdministrator(string username)
        {
            try
            {
                var user = GetUser(username);
                if (user == null)
                    return false;
                
                return user.UserRole == UserRole.SystemAdministrator || 
                       user.UserRole == UserRole.SecurityAdministrator ||
                       user.IsAdmin; // 兼容旧的 IsAdmin 字段
            }
            catch
            {
                return false;
            }
        }

        /// <summary>
        /// 检查用户是否有权限管理其他用户
        /// 注意：只有系统管理员有此权限
        /// </summary>
        public bool CanManageUsers(string username)
        {
            return IsSystemAdministrator(username);
        }

        /// <summary>
        /// 检查用户是否有权限管理MAC策略
        /// 注意：只有系统管理员有此权限
        /// </summary>
        public bool CanManageMACPolicy(string username)
        {
            return IsSystemAdministrator(username);
        }

        /// <summary>
        /// 检查用户是否有权限查看全部审计日志
        /// 注意：系统管理员和审计管理员有此权限
        /// </summary>
        public bool CanViewAllAuditLogs(string username)
        {
            return IsSystemAdministrator(username) || HasRole(username, UserRole.AuditAdministrator);
        }

        /// <summary>
        /// 检查用户是否有文件管理权限
        /// 注意：安全管理员和系统管理员都有此权限（但系统管理员只能删除非属主文件）
        /// </summary>
        public bool CanManageFiles(string username)
        {
            return IsSecurityAdministrator(username) || IsSystemAdministrator(username);
        }

        /// <summary>
        /// 获取角色描述
        /// </summary>
        public static string GetRoleDescription(UserRole role)
        {
            return role switch
            {
                UserRole.OrdinaryUser => "普通用户",
                UserRole.SecurityAdministrator => "安全管理员",
                UserRole.AuditAdministrator => "审计管理员",
                UserRole.SystemAdministrator => "系统管理员",
                _ => "未知角色"
            };
        }

        #endregion

        #region Bell-LaPadula 部门分类管理

        /// <summary>
        /// 设置用户的部门分类（Categories/Compartments）
        /// </summary>
        /// <param name="username">用户名</param>
        /// <param name="categories">部门分类集合，例如 {"NUC", "FINANCE"}</param>
        /// <returns>是否成功</returns>
        public bool SetUserCategories(string username, HashSet<string> categories)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Set(x => x.Categories, categories);
                var result = _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine(
                    $"[部门分类] 设置用户 {username} 的分类为: {{{string.Join(", ", categories)}}}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[部门分类] 设置用户分类失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 添加用户的部门分类
        /// </summary>
        public bool AddUserCategory(string username, string category)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.AddToSet(x => x.Categories, category);
                var result = _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[部门分类] 为用户 {username} 添加分类: {category}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[部门分类] 添加用户分类失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 移除用户的部门分类
        /// </summary>
        public bool RemoveUserCategory(string username, string category)
        {
            try
            {
                var filter = Builders<UserInfoMongo>.Filter.Eq(x => x.Username, username);
                var update = Builders<UserInfoMongo>.Update.Pull(x => x.Categories, category);
                var result = _usersCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[部门分类] 从用户 {username} 移除分类: {category}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[部门分类] 移除用户分类失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 设置资源的部门分类
        /// </summary>
        public bool SetResourceCategories(string resourceId, HashSet<string> categories)
        {
            try
            {
                var filter = Builders<AccessControlEntry>.Filter.Eq(x => x.ResourceId, resourceId);
                var update = Builders<AccessControlEntry>.Update.Set(x => x.Categories, categories);
                var result = _aclCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine(
                    $"[部门分类] 设置资源 {resourceId} 的分类为: {{{string.Join(", ", categories)}}}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[部门分类] 设置资源分类失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 添加资源的部门分类
        /// </summary>
        public bool AddResourceCategory(string resourceId, string category)
        {
            try
            {
                var filter = Builders<AccessControlEntry>.Filter.Eq(x => x.ResourceId, resourceId);
                var update = Builders<AccessControlEntry>.Update.AddToSet(x => x.Categories, category);
                var result = _aclCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[部门分类] 为资源 {resourceId} 添加分类: {category}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[部门分类] 添加资源分类失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 移除资源的部门分类
        /// </summary>
        public bool RemoveResourceCategory(string resourceId, string category)
        {
            try
            {
                var filter = Builders<AccessControlEntry>.Filter.Eq(x => x.ResourceId, resourceId);
                var update = Builders<AccessControlEntry>.Update.Pull(x => x.Categories, category);
                var result = _aclCollection.UpdateOne(filter, update);
                
                System.Diagnostics.Debug.WriteLine($"[部门分类] 从资源 {resourceId} 移除分类: {category}");
                return result.ModifiedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[部门分类] 移除资源分类失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取用户的完整安全标签（密级 + 部门分类）
        /// </summary>
        public (SecurityLabel label, HashSet<string> categories) GetUserSecurityLabel(string username)
        {
            try
            {
                var user = GetUser(username);
                if (user == null)
                {
                    return (SecurityLabel.Internal, new HashSet<string>());
                }
                
                return (user.SecurityLabel, user.Categories ?? new HashSet<string>());
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[部门分类] 获取用户安全标签失败: {ex.Message}");
                return (SecurityLabel.Internal, new HashSet<string>());
            }
        }

        /// <summary>
        /// 获取资源的完整安全标签（密级 + 部门分类）
        /// </summary>
        public (SecurityLabel label, HashSet<string> categories) GetResourceSecurityLabel(string resourceId)
        {
            try
            {
                var resource = GetResourceACL(resourceId);
                if (resource == null)
                {
                    return (SecurityLabel.Internal, new HashSet<string>());
                }
                
                return (resource.SecurityLabel, resource.Categories ?? new HashSet<string>());
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[部门分类] 获取资源安全标签失败: {ex.Message}");
                return (SecurityLabel.Internal, new HashSet<string>());
            }
        }

        #endregion

        #region 统计信息

        /// <summary>
        /// 获取统计信息
        /// </summary>
        public string GetStatistics()
        {
            try
            {
                var totalResources = _aclCollection.CountDocuments(_ => true);
                var totalLogs = _auditCollection.CountDocuments(_ => true);
                var publicResources = _aclCollection.CountDocuments(x => x.IsPublic);

                return $@"MongoDB DAC系统统计:
连接状态: {(IsConnected ? "已连接" : "未连接")}
总资源数: {totalResources}
公开资源数: {publicResources}
审计日志数: {totalLogs}
数据库: {_database.DatabaseNamespace.DatabaseName}";
            }
            catch (Exception ex)
            {
                return $"获取统计信息失败: {ex.Message}";
            }
        }

        #endregion
    }
}
