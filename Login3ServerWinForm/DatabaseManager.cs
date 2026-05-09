using Login3ServerWinForm;
using System;
using System.Collections.Generic;
using System.Data;
using System.Data.Common;
using System.Data.SqlClient;
using System.IO;

namespace Login3ServerWinForm
{

    /// <summary>
    /// 数据库管理类 - 与Login3客户端完全一致的数据库操作
    /// </summary>
    public class DatabaseManager
    {
        public enum LoginPolicyDecision
        {
            ALLOW,
            DENY_PENDING,
            DENY_REJECTED,
            DENY_LOCKED,
            DENY_EXPIRED,
            DENY_INACTIVE,
            DENY_TYPE_MISMATCH,
            DENY_NOT_FOUND
        }

        // 常量定义 - 与Login3完全一致
        public const int MAX_FAILED_ATTEMPTS = 3;
        public const int LOCKOUT_DURATION_SECONDS = 180; // 3分钟

        private string _connectionString = string.Empty;
        private SqlConnection _connection;       // 读写连接
        private SqlConnection _readConnection;   // 只读连接（最小权限）
        private bool _isConnected = false;
        private MongoDbManager _mongoManager;  // MongoDB管理器，用于同步删除
        private readonly SecurityPolicy _policy = new SecurityPolicy();
        private bool _useWindowsAuth = true;

        public DatabaseManager()
        {
            // 首先尝试验证数据库配置
            if (File.Exists("db_config.txt"))
            {
                LoadDatabaseConfig();
            }

            // 如果没有配置文件，使用默认连接字符串
            if (string.IsNullOrEmpty(_connectionString))
            {
                _connectionString = @"Data Source=DESKTOP-2M1J7JB\HOS;Initial Catalog=master;Integrated Security=SSPI;";
            }

            // 初始化MongoDB管理器
            try
            {
                _mongoManager = new MongoDbManager();
                if (_mongoManager.IsConnected)
                {
                    System.Diagnostics.Debug.WriteLine("DatabaseManager: MongoDB连接成功，将同步删除用户数据");
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"DatabaseManager: MongoDB连接失败 - {ex.Message}");
                _mongoManager = null;
            }
        }

        /// <summary>
        /// 从配置文件加载数据库配置 - 与Login3相同
        /// </summary>
        /// <summary>
        /// 从配置文件加载数据库配置 - 修复版本
        /// </summary>
        private string _dbUser = string.Empty;
        private string _dbPassword = string.Empty;

        private void LoadDatabaseConfig()
        {
            try
            {
                if (File.Exists("db_config.txt"))
                {
                    string serverName = "127.0.0.1";
                    string databaseName = "LoginDB";
                    bool useWindowsAuth = true;

                    string[] lines = File.ReadAllLines("db_config.txt");
                    foreach (string line in lines)
                    {
                        if (string.IsNullOrWhiteSpace(line) || line.TrimStart().StartsWith("#"))
                            continue;

                        var parts = line.Split('=', 2);
                        if (parts.Length != 2)
                            continue;

                        string key = parts[0].Trim().ToLower();
                        string value = parts[1].Trim();

                        if (key == "server") serverName = value;
                        else if (key == "database") databaseName = value;
                        else if (key == "usewindowsauth") useWindowsAuth = value.Equals("true", StringComparison.OrdinalIgnoreCase);
                        else if (key == "username") _dbUser = value;
                        else if (key == "password") _dbPassword = value;
                    }

                    _useWindowsAuth = useWindowsAuth;
                    _connectionString = useWindowsAuth
                        ? $@"Data Source={serverName};Initial Catalog={databaseName};Integrated Security=SSPI;"
                        : $@"Data Source={serverName};Initial Catalog={databaseName};User ID={_dbUser};Password={_dbPassword};";
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"加载数据库配置失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 连接到数据库 - 与Login3完全相同的逻辑
        /// </summary>
        /// <summary>
        /// 连接到数据库 - 修复版本
        /// </summary>
        public bool ConnectToDatabase()
        {
            try
            {
                if (_isConnected && _connection?.State == ConnectionState.Open)
                    return true;

                // 使用配置文件中的连接字符串或默认连接字符串
                string masterConnectionString = _connectionString;
                if (!masterConnectionString.Contains("Initial Catalog=master", StringComparison.OrdinalIgnoreCase))
                {
                    masterConnectionString = masterConnectionString + ";Initial Catalog=master";
                }

                // 首先连接到master数据库
                using (var masterConnection = new SqlConnection(masterConnectionString))
                {
                    masterConnection.Open();
                    System.Diagnostics.Debug.WriteLine("成功连接到 master 数据库");

                    // 创建LoginDB数据库
                    string createDbSql = @"
                IF NOT EXISTS (SELECT * FROM sys.databases WHERE name = 'LoginDB')
                BEGIN
                    CREATE DATABASE LoginDB;
                    PRINT 'LoginDB 数据库创建成功';
                END
                ELSE
                BEGIN
                    PRINT 'LoginDB 数据库已存在';
                END";

                    using (var cmd = new SqlCommand(createDbSql, masterConnection))
                    {
                        cmd.ExecuteNonQuery();
                    }

                    masterConnection.Close();
                }

                // 连接到LoginDB数据库
                // 从master连接字符串中提取服务器地址
                string serverAddress = _connectionString.Split(';')[0].Replace("Data Source=", "");
                string loginDbConnectionString = _useWindowsAuth
                    ? $@"Data Source={serverAddress};Initial Catalog=LoginDB;Integrated Security=SSPI;"
                    : $@"Data Source={serverAddress};Initial Catalog=LoginDB;User ID={_dbUser};Password={_dbPassword};";
                _connection = new SqlConnection(loginDbConnectionString);
                _connection.Open();
                System.Diagnostics.Debug.WriteLine("成功连接到 LoginDB 数据库");

                // 创建数据库表
                if (!CreateDatabaseAndTables())
                {
                    System.Diagnostics.Debug.WriteLine("创建数据库表失败");
                    return false;
                }

                _isConnected = true;
                System.Diagnostics.Debug.WriteLine("数据库连接和初始化完成");
                return true;
            }
            catch (SqlException sqlEx)
            {
                System.Diagnostics.Debug.WriteLine($"SQL Server 连接错误: {sqlEx.Message}");
                System.Diagnostics.Debug.WriteLine($"错误编号: {sqlEx.Number}");
                return false;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"数据库连接失败: {ex.Message}");
                System.Diagnostics.Debug.WriteLine($"堆栈跟踪: {ex.StackTrace}");
                return false;
            }
        }

        /// <summary>
        /// 断开数据库连接
        /// </summary>
        public void DisconnectFromDatabase()
        {
            if (_connection != null)
            {
                _connection.Close();
                _connection.Dispose();
                _connection = null;
            }
            if (_readConnection != null)
            {
                _readConnection.Close();
                _readConnection.Dispose();
                _readConnection = null;
            }
            _isConnected = false;
        }

        /// <summary>
        /// 检查数据库连接状态
        /// </summary>
        public bool IsConnected => _isConnected && _connection?.State == ConnectionState.Open;

        /// <summary>
        /// 获取只读连接（最小权限），用于SELECT查询
        /// </summary>
        private SqlConnection GetReadConnection()
        {
            if (_readConnection != null && _readConnection.State == ConnectionState.Open)
                return _readConnection;

            // 使用相同服务器地址，创建独立的只读连接
            string serverAddress = _connectionString.Split(';')[0].Replace("Data Source=", "");
            string readConnStr = _useWindowsAuth
                ? $@"Data Source={serverAddress};Initial Catalog=LoginDB;Integrated Security=SSPI;Application Name=Login3_ReadOnly;"
                : $@"Data Source={serverAddress};Initial Catalog=LoginDB;User ID={_dbUser};Password={_dbPassword};Application Name=Login3_ReadOnly;";

            _readConnection = new SqlConnection(readConnStr);
            _readConnection.Open();
            System.Diagnostics.Debug.WriteLine("只读数据库连接已建立 (Application Name=Login3_ReadOnly)");
            return _readConnection;
        }

        /// <summary>
        /// 创建数据库表 - 与Login3完全一致
        /// </summary>
        private bool CreateDatabaseAndTables()
        {
            try
            {
                if (!CreateUsersTable())
                    return false;

                if (!CreateAuditLogsTable())
                    return false;

                CreateViews();

                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"创建数据库表失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 创建DBMS原生视图（最小权限审计和查询优化）
        /// </summary>
        private void CreateViews()
        {
            try
            {
                string sql = @"
                    -- 已批准活跃用户视图（供认证查询使用）
                    IF OBJECT_ID('v_ApprovedUsers', 'V') IS NOT NULL
                        DROP VIEW v_ApprovedUsers;
                    EXEC('CREATE VIEW v_ApprovedUsers AS
                        SELECT Username, Email, Phone, UserType, LastLoginTime
                        FROM Users
                        WHERE ApprovalStatus = 1 AND IsLocked = 0');

                    -- 审计日志摘要视图
                    IF OBJECT_ID('v_AuditSummary', 'V') IS NOT NULL
                        DROP VIEW v_AuditSummary;
                    EXEC('CREATE VIEW v_AuditSummary AS
                        SELECT
                            LogType,
                            COUNT(*) AS EventCount,
                            MIN(Timestamp) AS FirstEvent,
                            MAX(Timestamp) AS LastEvent
                        FROM AuditLogs
                        GROUP BY LogType');

                    -- 安全事件视图（ACCESS_DENIED + 锁定 + 错误）
                    IF OBJECT_ID('v_SecurityEvents', 'V') IS NOT NULL
                        DROP VIEW v_SecurityEvents;
                    EXEC('CREATE VIEW v_SecurityEvents AS
                        SELECT Id, Timestamp, LogType, Username, Details, IpAddress,
                               Severity, ResourceId, Action, AccessGranted
                        FROM AuditLogs
                        WHERE LogType IN (3, 5, 8, 14)     -- FAILED, LOCKED, SYSTEM_ERROR, ACCESS_DENIED
                        ORDER BY Timestamp DESC')";

                using (var cmd = new SqlCommand(sql, _connection))
                {
                    cmd.ExecuteNonQuery();
                }
                System.Diagnostics.Debug.WriteLine("DBMS原生视图创建成功: v_ApprovedUsers, v_AuditSummary, v_SecurityEvents");
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"创建视图失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 创建Users表 - 与Login3完全相同
        /// </summary>
        private bool CreateUsersTable()
        {
            try
            {
                // 检测旧版表（C++客户端或其他版本建的，列名不匹配C#期望）
                bool rebuild = false;
                try
                {
                    using var checkCmd = new SqlCommand("SELECT Username FROM Users WHERE 1=0", _connection);
                    checkCmd.ExecuteNonQuery();
                }
                catch (SqlException)
                {
                    rebuild = true;
                }

                if (rebuild)
                {
                    System.Diagnostics.Debug.WriteLine("Users表列名不匹配，删除旧表重建...");
                    using var dropCmd = new SqlCommand("DROP TABLE Users", _connection);
                    dropCmd.ExecuteNonQuery();
                }

                string sql = @"
                    IF NOT EXISTS (SELECT * FROM sysobjects WHERE name='Users' AND xtype='U')
                    BEGIN
                        CREATE TABLE Users (
                            Username NVARCHAR(50) PRIMARY KEY,
                            Password NVARCHAR(255),
                            Email NVARCHAR(100),
                            Phone NVARCHAR(20),
                            UserType INT,
                            FailedLoginAttempts INT DEFAULT 0,
                            ApprovalStatus INT DEFAULT 0,
                            IsLocked BIT DEFAULT 0,
                            LastLoginTime DATETIME NULL,
                            PasswordChangedTime DATETIME NULL,
                            LastActivityTime DATETIME NULL,
                            PasswordChallengeN INT DEFAULT 1000,
                            PasswordChallengeR NVARCHAR(50) DEFAULT ''
                        )
                    END

                    IF COL_LENGTH('Users', 'PasswordChangedTime') IS NULL
                        ALTER TABLE Users ADD PasswordChangedTime DATETIME NULL

                    IF COL_LENGTH('Users', 'LastActivityTime') IS NULL
                        ALTER TABLE Users ADD LastActivityTime DATETIME NULL

                    IF COL_LENGTH('Users', 'IsLocked') IS NULL
                        ALTER TABLE Users ADD IsLocked BIT DEFAULT 0

                    IF COL_LENGTH('Users', 'LastLoginTime') IS NULL
                        ALTER TABLE Users ADD LastLoginTime DATETIME NULL

                    -- C++客户端兼容列
                    IF COL_LENGTH('Users', 'LockStartTime') IS NULL
                        ALTER TABLE Users ADD LockStartTime DATETIME NULL

                    IF COL_LENGTH('Users', 'LockoutEndTime') IS NULL
                        ALTER TABLE Users ADD LockoutEndTime DATETIME NULL";

                using (var cmd = new SqlCommand(sql, _connection))
                {
                    cmd.ExecuteNonQuery();
                }

                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"创建Users表失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 创建AuditLogs表 - 与Login3完全相同
        /// </summary>
        private bool CreateAuditLogsTable()
        {
            try
            {
                // 检测旧版表
                bool rebuild = false;
                try
                {
                    using var checkCmd = new SqlCommand("SELECT LogType FROM AuditLogs WHERE 1=0", _connection);
                    checkCmd.ExecuteNonQuery();
                }
                catch (SqlException)
                {
                    rebuild = true;
                }

                if (rebuild)
                {
                    System.Diagnostics.Debug.WriteLine("AuditLogs表列名不匹配，删除旧表重建...");
                    using var dropCmd = new SqlCommand("DROP TABLE AuditLogs", _connection);
                    dropCmd.ExecuteNonQuery();
                }

                string sql = @"
                    IF NOT EXISTS (SELECT * FROM sysobjects WHERE name='AuditLogs' AND xtype='U')
                    BEGIN
                        CREATE TABLE AuditLogs (
                            Id INT IDENTITY(1,1) PRIMARY KEY,
                            Timestamp DATETIME DEFAULT GETDATE(),
                            LogType INT,
                            Username NVARCHAR(50),
                            Details NVARCHAR(500),
                            IpAddress NVARCHAR(50),
                            Severity INT DEFAULT 0,
                            ResourceId NVARCHAR(100) NULL,
                            Action NVARCHAR(50) NULL,
                            AccessGranted BIT NULL,
                            CorrelationId NVARCHAR(50) NULL
                        )
                    END

                    IF COL_LENGTH('AuditLogs', 'Severity') IS NULL
                        ALTER TABLE AuditLogs ADD Severity INT DEFAULT 0

                    IF COL_LENGTH('AuditLogs', 'ResourceId') IS NULL
                        ALTER TABLE AuditLogs ADD ResourceId NVARCHAR(100) NULL

                    IF COL_LENGTH('AuditLogs', 'Action') IS NULL
                        ALTER TABLE AuditLogs ADD Action NVARCHAR(50) NULL

                    IF COL_LENGTH('AuditLogs', 'AccessGranted') IS NULL
                        ALTER TABLE AuditLogs ADD AccessGranted BIT NULL

                    IF COL_LENGTH('AuditLogs', 'CorrelationId') IS NULL
                        ALTER TABLE AuditLogs ADD CorrelationId NVARCHAR(50) NULL";

                using (var cmd = new SqlCommand(sql, _connection))
                {
                    cmd.ExecuteNonQuery();
                }

                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"创建AuditLogs表失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 添加用户 - 同时添加到SQL Server和MongoDB
        /// </summary>
        public bool AddUser(UserInfo user)
        {
            try
            {
                // 1. 添加到SQL Server
                string sql = @"
                    INSERT INTO Users (Username, Password, Email, Phone, UserType, FailedLoginAttempts, ApprovalStatus, IsLocked)
                    VALUES (@Username, @Password, @Email, @Phone, @UserType, @FailedLoginAttempts, @ApprovalStatus, @IsLocked)";

                using (var cmd = new SqlCommand(sql, _connection))
                {
                    cmd.Parameters.AddWithValue("@Username", user.Username);
                    cmd.Parameters.AddWithValue("@Password", user.Password);
                    cmd.Parameters.AddWithValue("@Email", user.Email);
                    cmd.Parameters.AddWithValue("@Phone", user.Phone);
                    cmd.Parameters.AddWithValue("@UserType", (int)user.UserType);
                    cmd.Parameters.AddWithValue("@FailedLoginAttempts", user.FailedLoginAttempts);
                    cmd.Parameters.AddWithValue("@ApprovalStatus", (int)user.ApprovalStatus);
                    cmd.Parameters.AddWithValue("@IsLocked", user.IsLocked);

                    cmd.ExecuteNonQuery();
                }

                // 2. 同步添加到MongoDB
                if (_mongoManager != null && _mongoManager.IsConnected)
                {
                    bool mongoCreated = _mongoManager.CreateUser(
                        user.Username,
                        user.Password,
                        user.Email,
                        user.Phone,
                        user.UserType == UserType.SYSTEM_ADMIN || user.UserType == UserType.SECURITY_ADMIN
                    );
                    if (mongoCreated)
                    {
                        System.Diagnostics.Debug.WriteLine($"用户 {user.Username} 已同步到MongoDB");
                    }
                    else
                    {
                        System.Diagnostics.Debug.WriteLine($"警告: 用户 {user.Username} 同步到MongoDB失败");
                    }
                }
                else
                {
                    System.Diagnostics.Debug.WriteLine("警告: MongoDB未连接，无法同步添加用户");
                }

                // 记录审计日志
                LogAuditEvent(AuditLogType.USER_REGISTERED, user.Username, "User registered", "");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"添加用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 更新用户信息 - 同时更新SQL Server和MongoDB
        /// </summary>
        public bool UpdateUser(UserInfo user)
        {
            try
            {
                // 1. 更新SQL Server
                string sql = @"
                    UPDATE Users SET 
                        Password = @Password,
                        Email = @Email,
                        Phone = @Phone,
                        UserType = @UserType,
                        FailedLoginAttempts = @FailedLoginAttempts,
                        ApprovalStatus = @ApprovalStatus
                    WHERE Username = @Username";

                using (var cmd = new SqlCommand(sql, _connection))
                {
                    cmd.Parameters.AddWithValue("@Username", user.Username);
                    cmd.Parameters.AddWithValue("@Password", user.Password);
                    cmd.Parameters.AddWithValue("@Email", user.Email);
                    cmd.Parameters.AddWithValue("@Phone", user.Phone);
                    cmd.Parameters.AddWithValue("@UserType", (int)user.UserType);
                    cmd.Parameters.AddWithValue("@FailedLoginAttempts", user.FailedLoginAttempts);
                    cmd.Parameters.AddWithValue("@ApprovalStatus", (int)user.ApprovalStatus);

                    cmd.ExecuteNonQuery();
                }

                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"更新用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 删除用户 - 仅SQL Server
        /// </summary>
        public bool DeleteUser(string username)
        {
            try
            {
                string sql = "DELETE FROM Users WHERE Username = @Username";
                using (var cmd = new SqlCommand(sql, _connection))
                {
                    cmd.Parameters.AddWithValue("@Username", username);
                    cmd.ExecuteNonQuery();
                }

                LogAuditEvent(AuditLogType.SYSTEM_ERROR, username, "User deleted from SQL Server", "");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"删除用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 根据用户名获取用户信息 - 仅SQL Server
        /// </summary>
        public UserInfo GetUser(string username)
        {
            try
            {
                string sql = "SELECT * FROM Users WHERE Username = @Username";
                using (var cmd = new SqlCommand(sql, GetReadConnection()))
                {
                    cmd.Parameters.AddWithValue("@Username", username);
                    using (var reader = cmd.ExecuteReader())
                    {
                        if (reader.Read())
                        {
                            System.Diagnostics.Debug.WriteLine($"[SQL获取用户] 从SQL Server获取用户: {username}");
                            return MapUserFromReader(reader);
                        }
                    }
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取用户信息失败: {ex.Message}");
            }
            return null;
        }

        /// <summary>
        /// 获取所有用户信息 - MongoDB优先
        /// </summary>
        public List<UserInfo> GetAllUsers()
        {
            var users = new List<UserInfo>();
        
            // 只从 SQL Server 读取（不再使用 MongoDB）
            try
            {
                string sql = "SELECT * FROM Users ORDER BY Username";
                using (var cmd = new SqlCommand(sql, GetReadConnection()))
                using (var reader = cmd.ExecuteReader())
                {
                    while (reader.Read())
                    {
                        users.Add(MapUserFromReader(reader));
                    }
                }
                System.Diagnostics.Debug.WriteLine($"[从 SQL Server 获取用户列表] {users.Count} 个用户");
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取用户列表失败: {ex.Message}");
            }
            return users;
        }

        /// <summary>
        /// 更新用户密码 - 同时更新SQL Server和MongoDB
        /// </summary>
        public bool UpdatePassword(string username, string newPassword)
        {
            if (!IsConnected) return false;

            try
            {
                // 1. 更新SQL Server
                const string query = @"
                    UPDATE Users 
                    SET Password = @Password 
                    WHERE Username = @Username";

                using (var command = _connection.CreateCommand())
                {
                    command.CommandText = query;
                    command.Parameters.AddWithValue("@Password", newPassword);
                    command.Parameters.AddWithValue("@Username", username);

                    int rowsAffected = command.ExecuteNonQuery();

                    if (rowsAffected > 0)
                    {
                        LogAuditEvent(AuditLogType.PASSWORD_RESET_SUCCESS, username, "密码更新成功");
                        return true;
                    }
                    else
                    {
                        LogAuditEvent(AuditLogType.PASSWORD_RESET_FAILED, username, "密码更新失败 - 用户不存在");
                        return false;
                    }
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"更新密码失败: {ex.Message}");
                LogAuditEvent(AuditLogType.PASSWORD_RESET_FAILED, username, $"密码更新失败 - {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 更新密码并重置挑战值N - 同时更新SQL Server和MongoDB
        /// </summary>
        public bool UpdatePasswordAndResetChallenge(string username, string newPassword, string newChallengeR, int newChallengeN = 1000)
        {
            if (!IsConnected) return false;

            try
            {
                // 🔧 添加调试日志
                System.Diagnostics.Debug.WriteLine("========================================");
                System.Diagnostics.Debug.WriteLine($"[UpdatePasswordAndResetChallenge] 用户: {username}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 N = {newChallengeN}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 R = {newChallengeR}");
                System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 Password = {newPassword}");
                
                // 1. 更新SQL Server
                const string query = @"
                    UPDATE Users 
                    SET Password = @Password, 
                        PasswordChangedTime = GETDATE(),
                        PasswordChallengeN = @ChallengeN,
                        PasswordChallengeR = @ChallengeR
                    WHERE Username = @Username";

                using (var command = _connection.CreateCommand())
                {
                    command.CommandText = query;
                    command.Parameters.AddWithValue("@Password", newPassword);
                    command.Parameters.AddWithValue("@ChallengeN", newChallengeN);
                    command.Parameters.AddWithValue("@ChallengeR", newChallengeR);
                    command.Parameters.AddWithValue("@Username", username);

                    int rowsAffected = command.ExecuteNonQuery();
                    
                    System.Diagnostics.Debug.WriteLine($"影响行数: {rowsAffected}");

                    if (rowsAffected > 0)
                    {
                        // 🔧 验证更新后的值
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

                        // 2. 同步更新MongoDB
                        if (_mongoManager != null && _mongoManager.IsConnected)
                        {
                            var mongoUser = _mongoManager.GetUser(username);
                            if (mongoUser != null)
                            {
                                // 更新MongoDB用户密码和挑战值
                                mongoUser.Password = newPassword;
                                mongoUser.PasswordChallengeN = newChallengeN;
                                mongoUser.PasswordChallengeR = newChallengeR;

                                bool mongoUpdated = _mongoManager.UpdateUser(username, mongoUser);
                                if (mongoUpdated)
                                {
                                    System.Diagnostics.Debug.WriteLine($"用户 {username} 密码和挑战值已同步更新到MongoDB");
                                }
                                else
                                {
                                    System.Diagnostics.Debug.WriteLine($"警告: 用户 {username} 密码和挑战值同步更新到MongoDB失败");
                                }
                            }
                            else
                            {
                                System.Diagnostics.Debug.WriteLine($"警告: MongoDB中不存在用户 {username}");
                            }
                        }
                        else
                        {
                            System.Diagnostics.Debug.WriteLine("警告: MongoDB未连接，无法同步更新密码和挑战值");
                        }

                        System.Diagnostics.Debug.WriteLine("========================================");
                        
                        LogAuditEvent(AuditLogType.PASSWORD_RESET_SUCCESS, username, "密码更新且挑战值重置成功");
                        return true;
                    }
                    else
                    {
                        System.Diagnostics.Debug.WriteLine("[错误] 没有行被更新 - 用户不存在");
                        System.Diagnostics.Debug.WriteLine("========================================");
                        LogAuditEvent(AuditLogType.PASSWORD_RESET_FAILED, username, "密码更新失败 - 用户不存在");
                        return false;
                    }
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[异常] 更新密码和重置挑战值失败: {ex.Message}");
                System.Diagnostics.Debug.WriteLine($"[异常] 堆栈跟踪: {ex.StackTrace}");
                System.Diagnostics.Debug.WriteLine("========================================");
                LogAuditEvent(AuditLogType.PASSWORD_RESET_FAILED, username, $"更新失败 - {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 验证登录 - 与Login3完全相同的逻辑
        /// </summary>
        public bool ValidateLogin(string username, string password)
        {
            if (!IsConnected) return false;

            try
            {
                var user = GetUser(username);
                if (user == null || user.Password != password || user.ApprovalStatus != UserApprovalStatus.APPROVED || user.IsLocked)
                {
                    RecordFailedLogin(username);
                    return false;
                }

                if (user.FailedLoginAttempts >= _policy.UserLifecycle.MaxFailedAttempts)
                {
                    user.IsLocked = true;
                    UpdateUser(user);
                    return false;
                }

                ResetFailedAttempts(username);
                user.LastLoginTime = DateTime.Now;
                UpdateUser(user);
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"验证登录失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 记录失败登录 - 与Login3完全相同的逻辑
        /// </summary>
        public void RecordFailedLogin(string username)
        {
            try
            {
                var user = GetUser(username);
                if (user == null) return;

                if (user.IsLocked)
                    return;

                user.FailedLoginAttempts++;
                if (user.FailedLoginAttempts >= _policy.UserLifecycle.MaxFailedAttempts)
                {
                    user.IsLocked = true;
                }

                UpdateUser(user);
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"记录失败登录失败: {ex.Message}");
            }
        }

        public bool ResetFailedAttempts(string username)
        {
            try
            {
                var user = GetUser(username);
                if (user == null) return false;

                user.FailedLoginAttempts = 0;
                user.IsLocked = false;

                UpdateUser(user);
                LogAuditEvent(AuditLogType.USER_LOGIN_SUCCESS, username, "Failed login attempts reset", "");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"ResetFailedAttempts error: {ex.Message}");
                return false;
            }
        }



        /// <summary>
        /// 批准用户
        /// </summary>
        public bool ApproveUser(string username)
        {
            try
            {
                var user = GetUser(username);
                if (user != null)
                {
                    user.ApprovalStatus = UserApprovalStatus.APPROVED;
                    bool success = UpdateUser(user);
                    if (success)
                    {
                        LogAuditEvent(AuditLogType.USER_APPROVED, username, "User approved", "");
                    }
                    return success;
                }
                return false;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"批准用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 拒绝用户
        /// </summary>
        public bool RejectUser(string username)
        {
            try
            {
                var user = GetUser(username);
                if (user != null)
                {
                    user.ApprovalStatus = UserApprovalStatus.REJECTED;
                    bool success = UpdateUser(user);
                    if (success)
                    {
                        LogAuditEvent(AuditLogType.USER_REJECTED, username, "User rejected", "");
                    }
                    return success;
                }
                return false;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"拒绝用户失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取待审核用户列表 - 仅SQL Server
        /// </summary>
        public List<UserInfo> GetPendingApprovalUsers()
        {
            var users = new List<UserInfo>();

            try
            {
                string sql = "SELECT * FROM Users WHERE ApprovalStatus = 0 ORDER BY Username";
                using (var cmd = new SqlCommand(sql, GetReadConnection()))
                using (var reader = cmd.ExecuteReader())
                {
                    while (reader.Read())
                    {
                        users.Add(MapUserFromReader(reader));
                    }
                }
                System.Diagnostics.Debug.WriteLine($"[SQL获取待审核用户] {users.Count} 个用户");
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取待审核用户失败: {ex.Message}");
            }
            return users;
        }

        /// <summary>
        /// 记录审计事件 - 仅写入SQL Server（旧版兼容）
        /// </summary>
        public void LogAuditEvent(AuditLogType logType, string username, string details, string ipAddress = "")
        {
            LogAuditEvent(logType, username, details, ipAddress, severity: 0, resourceId: null, action: null, accessGranted: null);
        }

        /// <summary>
        /// 记录审计事件 - 结构化版本（统一schema）
        /// </summary>
        public void LogAuditEvent(AuditLogType logType, string username, string details, string ipAddress,
            int severity, string resourceId, string action, bool? accessGranted, string correlationId = null)
        {
            try
            {
                string sql = @"
                    INSERT INTO AuditLogs (Timestamp, LogType, Username, Details, IpAddress, Severity, ResourceId, Action, AccessGranted, CorrelationId)
                    VALUES (@Timestamp, @LogType, @Username, @Details, @IpAddress, @Severity, @ResourceId, @Action, @AccessGranted, @CorrelationId)";

                using (var cmd = new SqlCommand(sql, _connection))
                {
                    cmd.Parameters.AddWithValue("@Timestamp", DateTime.Now);
                    cmd.Parameters.AddWithValue("@LogType", (int)logType);
                    cmd.Parameters.AddWithValue("@Username", username);
                    cmd.Parameters.AddWithValue("@Details", details ?? (object)DBNull.Value);
                    cmd.Parameters.AddWithValue("@IpAddress", ipAddress ?? (object)DBNull.Value);
                    cmd.Parameters.AddWithValue("@Severity", severity);
                    cmd.Parameters.AddWithValue("@ResourceId", (object)resourceId ?? DBNull.Value);
                    cmd.Parameters.AddWithValue("@Action", (object)action ?? DBNull.Value);
                    cmd.Parameters.AddWithValue("@AccessGranted", (object)accessGranted ?? DBNull.Value);
                    cmd.Parameters.AddWithValue("@CorrelationId", (object)correlationId ?? DBNull.Value);

                    cmd.ExecuteNonQuery();
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"记录审计事件失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 获取审计日志 - 仅SQL Server
        /// </summary>
        public DataTable GetAuditLogs()
        {
            try
            {
                string sql = "SELECT * FROM AuditLogs ORDER BY Timestamp DESC";
                var dt = new DataTable();

                using (var cmd = new SqlCommand(sql, GetReadConnection()))
                using (var adapter = new SqlDataAdapter(cmd))
                {
                    adapter.Fill(dt);
                }

                System.Diagnostics.Debug.WriteLine($"[SQL获取审计日志] {dt.Rows.Count} 条");
                return dt;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取审计日志失败: {ex.Message}");
                return new DataTable();
            }
        }

        /// <summary>
        /// 获取数据库状态信息
        /// </summary>
        public string GetDatabaseStatus()
        {
            try
            {
                var users = GetAllUsers();
                var pendingUsers = GetPendingApprovalUsers();

                return $@"数据库状态信息:
连接状态: {(IsConnected ? "已连接" : "未连接")}
数据库: LoginDB
用户总数: {users.Count}
待审核用户: {pendingUsers.Count}
服务器: DESKTOP-2M1J7JB\HOS
认证方式: Windows集成认证
当前密码策略: 最小长度 {_policy.Password.MinLength}, 复杂度启用
当前访问控制: {_policy.Access.Mode}, 默认拒绝 {_policy.Access.DefaultDeny}";
            }
            catch (Exception ex)
            {
                return $"获取数据库状态失败: {ex.Message}";
            }
        }

        /// <summary>
        /// 从数据读取器映射用户信息 - 与Login3完全一致的字段映射
        /// </summary>
        private UserInfo MapUserFromReader(IDataReader reader)
        {
            return new UserInfo
            {
                Username = reader["Username"]?.ToString() ?? string.Empty,
                Password = reader["Password"]?.ToString() ?? string.Empty,
                Email = reader["Email"]?.ToString() ?? string.Empty,
                Phone = reader["Phone"]?.ToString() ?? string.Empty,
                UserType = (UserType)Convert.ToInt32(reader["UserType"] ?? 0),
                FailedLoginAttempts = Convert.ToInt32(reader["FailedLoginAttempts"] ?? 0),
                ApprovalStatus = (UserApprovalStatus)Convert.ToInt32(reader["ApprovalStatus"] ?? 0),
                IsLocked = reader["IsLocked"] != DBNull.Value && Convert.ToBoolean(reader["IsLocked"]),
                LastLoginTime = reader["LastLoginTime"] == DBNull.Value ? null : (DateTime?)Convert.ToDateTime(reader["LastLoginTime"]),
                PasswordChangedTime = reader["PasswordChangedTime"] == DBNull.Value ? null : (DateTime?)Convert.ToDateTime(reader["PasswordChangedTime"]),
                LastActivityTime = reader["LastActivityTime"] == DBNull.Value ? null : (DateTime?)Convert.ToDateTime(reader["LastActivityTime"])
            };
        }

        /// <summary>
        /// 从MongoDB用户数据转换为UserInfo
        /// </summary>
        private UserInfo ConvertMongoUserToUserInfo(UserInfoMongo mongoUser)
        {
            return new UserInfo
            {
                Username = mongoUser.Username,
                Password = mongoUser.Password,
                Email = mongoUser.Email,
                Phone = mongoUser.Phone,
                UserType = (UserType)mongoUser.UserType,
                FailedLoginAttempts = mongoUser.FailedLoginAttempts,
                ApprovalStatus = (UserApprovalStatus)mongoUser.ApprovalStatus,
                IsLocked = mongoUser.IsLocked,
                PasswordChallengeN = mongoUser.PasswordChallengeN,
                PasswordChallengeR = mongoUser.PasswordChallengeR
            };
        }

        /// <summary>
        /// 检查用户名是否存在 - 仅SQL Server
        /// </summary>
        public bool IsUsernameExists(string username)
        {
            try
            {
                string sql = "SELECT COUNT(*) FROM Users WHERE Username = @Username";
                using (var cmd = new SqlCommand(sql, GetReadConnection()))
                {
                    cmd.Parameters.AddWithValue("@Username", username);
                    int count = Convert.ToInt32(cmd.ExecuteScalar());
                    return count > 0;
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"检查用户名存在性失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查邮箱是否存在 - 仅SQL Server
        /// </summary>
        public bool IsEmailExists(string email)
        {
            try
            {
                string sql = "SELECT COUNT(*) FROM Users WHERE Email = @Email";
                using (var cmd = new SqlCommand(sql, GetReadConnection()))
                {
                    cmd.Parameters.AddWithValue("@Email", email);
                    int count = Convert.ToInt32(cmd.ExecuteScalar());
                    return count > 0;
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"检查邮箱存在性失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查手机号是否存在 - 仅SQL Server
        /// </summary>
        public bool IsPhoneExists(string phone)
        {
            try
            {
                string sql = "SELECT COUNT(*) FROM Users WHERE Phone = @Phone";
                using (var cmd = new SqlCommand(sql, GetReadConnection()))
                {
                    cmd.Parameters.AddWithValue("@Phone", phone);
                    int count = Convert.ToInt32(cmd.ExecuteScalar());
                    return count > 0;
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"检查手机号存在性失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查注册信息是否有效 - 支持REGISTER_CHECK命令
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
                System.Diagnostics.Debug.WriteLine($"检查注册信息失败: {ex.Message}");
                return "ERROR|Database error";
            }
        }

        /// <summary>
        /// 获取用户挑战值信息 - 只从 SQL Server 读取
        /// </summary>
        public UserInfo GetUserChallenge(string username)
        {
            // 只从 SQL Server 读取（不再使用 MongoDB）
            if (!_isConnected) return null;
                    
            try
            {
                string sql = "SELECT Username, Password, Email, Phone, UserType, FailedLoginAttempts, ApprovalStatus, IsLocked, LastLoginTime, PasswordChangedTime, LastActivityTime, PasswordChallengeN, PasswordChallengeR FROM Users WHERE Username = @Username";
                using var cmd = new SqlCommand(sql, GetReadConnection());
                cmd.Parameters.AddWithValue("@Username", username);
                using var r = cmd.ExecuteReader();
                if (r.Read())
                {
                    System.Diagnostics.Debug.WriteLine($"[从 SQL Server 获取用户挑战值] {username}, UserType={(int)r["UserType"]}");
                    return new UserInfo
                    {
                        Username = r["Username"].ToString() ?? "",
                        Password = r["Password"].ToString() ?? "",
                        Email = r["Email"].ToString() ?? "",
                        Phone = r["Phone"].ToString() ?? "",
                        UserType = (UserType)(int)r["UserType"],
                        FailedLoginAttempts = (int)r["FailedLoginAttempts"],
                        ApprovalStatus = (UserApprovalStatus)(int)r["ApprovalStatus"],
                        IsLocked = r["IsLocked"] != DBNull.Value && Convert.ToBoolean(r["IsLocked"]),
                        LastLoginTime = r["LastLoginTime"] == DBNull.Value ? null : (DateTime?)Convert.ToDateTime(r["LastLoginTime"]),
                        PasswordChangedTime = r["PasswordChangedTime"] == DBNull.Value ? null : (DateTime?)Convert.ToDateTime(r["PasswordChangedTime"]),
                        LastActivityTime = r["LastActivityTime"] == DBNull.Value ? null : (DateTime?)Convert.ToDateTime(r["LastActivityTime"]),
                        PasswordChallengeN = r["PasswordChallengeN"] is DBNull ? 1000 : (int)r["PasswordChallengeN"],
                        PasswordChallengeR = r["PasswordChallengeR"]?.ToString() ?? ""
                    };
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取用户挑战值失败: {ex.Message}");
            }
            return null;
        }

        /// <summary>
        /// 注册用户并设置挑战值 - 同时写入SQL Server和MongoDB
        /// </summary>
        public bool RegisterUserWithChallenge(string username, string email, string phone, string hash, int n, string r)
        {
            if (!_isConnected) 
            {
                System.Diagnostics.Debug.WriteLine("注册失败: 数据库未连接");
                return false;
            }
            
            // 1. 写入SQL Server
            string sql = @"INSERT INTO Users (Username, Password, Email, Phone, UserType, ApprovalStatus, FailedLoginAttempts, PasswordChangedTime, PasswordChallengeN, PasswordChallengeR)
                   VALUES (@u, @p, @e, @ph, 0, 0, 0, GETDATE(), @n, @r)";
            
            // 关键修复：使用显式事务确保数据持久化
            SqlTransaction transaction = null;
            try 
            {   
                // 开始事务
                transaction = _connection.BeginTransaction();
                System.Diagnostics.Debug.WriteLine("开始数据库事务");
                
                using var cmd = new SqlCommand(sql, _connection, transaction);
                cmd.Parameters.AddWithValue("@u", username);
                cmd.Parameters.AddWithValue("@p", hash);
                cmd.Parameters.AddWithValue("@e", email);
                cmd.Parameters.AddWithValue("@ph", phone ?? (object)DBNull.Value);
                cmd.Parameters.AddWithValue("@n", n);
                cmd.Parameters.AddWithValue("@r", r);
                
                System.Diagnostics.Debug.WriteLine("========================================");
                System.Diagnostics.Debug.WriteLine($"[数据库注册] 用户: {username}");
                System.Diagnostics.Debug.WriteLine($"[数据库注册] 存储的哈希: {hash}");
                System.Diagnostics.Debug.WriteLine($"[数据库注册] N值: {n}");
                System.Diagnostics.Debug.WriteLine($"[数据库注册] R值: {r}");
                System.Diagnostics.Debug.WriteLine("========================================");
                
                int rowsAffected = cmd.ExecuteNonQuery();
                System.Diagnostics.Debug.WriteLine($"注册尝试结果: 影响行数 = {rowsAffected}");
                
                // 提交事务
                transaction.Commit();
                System.Diagnostics.Debug.WriteLine("事务已提交，数据已持久化");
                
                // 验证数据是否正确写入
                var verifyUser = GetUserChallenge(username);
                if (verifyUser != null) 
                {
                    System.Diagnostics.Debug.WriteLine("========================================");
                    System.Diagnostics.Debug.WriteLine($"[数据库验证] 用户: {username}");
                    System.Diagnostics.Debug.WriteLine($"[数据库验证] 实际存储的哈希: {verifyUser.Password}");
                    System.Diagnostics.Debug.WriteLine($"[数据库验证] 实际N值: {verifyUser.PasswordChallengeN}");
                    System.Diagnostics.Debug.WriteLine($"[数据库验证] 实际R值: {verifyUser.PasswordChallengeR}");
                    
                    if (verifyUser.Password != hash) 
                    {
                        System.Diagnostics.Debug.WriteLine($"[警告] 数据库中的哈希与预期不一致！");
                        System.Diagnostics.Debug.WriteLine($"[警告] 预期: {hash}");
                        System.Diagnostics.Debug.WriteLine($"[警告] 实际: {verifyUser.Password}");
                    } 
                    else 
                    {
                        System.Diagnostics.Debug.WriteLine($"[成功] 数据库存储验证通过！");
                    }
                    System.Diagnostics.Debug.WriteLine("========================================");
                }

                return rowsAffected > 0; 
            }  
            catch (Exception ex)
            { 
                System.Diagnostics.Debug.WriteLine($"注册失败异常: {ex.Message}\n{ex.StackTrace}");
                
                // 出现异常时回滚事务
                if (transaction != null)
                {   
                    try
                    {   
                        transaction.Rollback();
                        System.Diagnostics.Debug.WriteLine("事务已回滚");
                    }
                    catch (Exception rollbackEx)
                    {   
                        System.Diagnostics.Debug.WriteLine($"回滚事务失败: {rollbackEx.Message}");
                    }
                }
                
                return false;
            }
        }

        /// <summary>
        /// 更新用户挑战值 - 同时更新SQL Server和MongoDB
        /// </summary>
        public bool UpdateUserChallenge(string username, string hash, int n, string r)
        {
            if (!_isConnected) return false;
            
            // 添加调试日志
            System.Diagnostics.Debug.WriteLine("========================================");
            System.Diagnostics.Debug.WriteLine($"[UpdateUserChallenge] 用户: {username}");
            System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 N = {n}");
            System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 R = {r}");
            System.Diagnostics.Debug.WriteLine($"[更新前] 准备设置 Hash = {hash}");
            
            // 1. 更新SQL Server
            string sql = "UPDATE Users SET Password=@p, PasswordChallengeN=@n, PasswordChallengeR=@r WHERE Username=@u";
            using var cmd = new SqlCommand(sql, _connection);
            cmd.Parameters.AddWithValue("@p", hash);
            cmd.Parameters.AddWithValue("@n", n);
            cmd.Parameters.AddWithValue("@r", r);
            cmd.Parameters.AddWithValue("@u", username);
            
            int rowsAffected = cmd.ExecuteNonQuery();
            
            // 验证更新后的值
            var updatedUser = GetUserChallenge(username);
            if (updatedUser != null)
            {
                System.Diagnostics.Debug.WriteLine($"[更新后] 实际N值 = {updatedUser.PasswordChallengeN}");
                System.Diagnostics.Debug.WriteLine($"[更新后] 实际R值 = {updatedUser.PasswordChallengeR}");
                
                if (updatedUser.PasswordChallengeN != n)
                {
                    System.Diagnostics.Debug.WriteLine($"[警告] N值不匹配！期望={n}, 实际={updatedUser.PasswordChallengeN}");
                }
            }

            System.Diagnostics.Debug.WriteLine("========================================");
            
            return rowsAffected > 0;
        }

        public bool IncrementFailedLogin(string username, int maxFailedAttempts)
        {
            if (!_isConnected) return false;
            string sql = @"UPDATE Users
                   SET FailedLoginAttempts = FailedLoginAttempts + 1,
                       IsLocked = CASE WHEN FailedLoginAttempts + 1 >= @MaxFailedAttempts THEN 1 ELSE IsLocked END,
                       LastActivityTime = GETDATE()
                   WHERE Username = @Username";
            using var cmd = new SqlCommand(sql, _connection);
            cmd.Parameters.AddWithValue("@Username", username);
            cmd.Parameters.AddWithValue("@MaxFailedAttempts", maxFailedAttempts);
            return cmd.ExecuteNonQuery() > 0;
        }

        public bool UpdateLoginSuccessState(string username)
        {
            if (!_isConnected) return false;
            string sql = @"UPDATE Users
                   SET FailedLoginAttempts = 0,
                       IsLocked = 0,
                       LastLoginTime = GETDATE(),
                       LastActivityTime = GETDATE()
                   WHERE Username = @Username";
            using var cmd = new SqlCommand(sql, _connection);
            cmd.Parameters.AddWithValue("@Username", username);
            return cmd.ExecuteNonQuery() > 0;
        }

        public bool UnlockUser(string username)
        {
            if (!_isConnected) return false;
            string sql = @"UPDATE Users
                   SET IsLocked = 0,
                       FailedLoginAttempts = 0,
                       LastActivityTime = GETDATE()
                   WHERE Username = @Username";
            using var cmd = new SqlCommand(sql, _connection);
            cmd.Parameters.AddWithValue("@Username", username);
            return cmd.ExecuteNonQuery() > 0;
        }

        public LoginPolicyDecision EvaluateLoginPolicy(string username, UserType selectedUserType, out string reason)
        {
            reason = string.Empty;

            var user = GetUserChallenge(username);
            if (user == null)
            {
                reason = "用户不存在";
                return LoginPolicyDecision.DENY_NOT_FOUND;
            }

            if (user.ApprovalStatus == UserApprovalStatus.PENDING)
            {
                reason = "账户待审批";
                return LoginPolicyDecision.DENY_PENDING;
            }

            if (user.ApprovalStatus == UserApprovalStatus.REJECTED)
            {
                reason = "账户已拒绝";
                return LoginPolicyDecision.DENY_REJECTED;
            }

            if (user.IsLocked)
            {
                reason = "账户已锁定";
                return LoginPolicyDecision.DENY_LOCKED;
            }

            if (IsPasswordExpired(user))
            {
                reason = "密码已过期";
                return LoginPolicyDecision.DENY_EXPIRED;
            }

            if (IsZombieAccount(user))
            {
                reason = "账户已失效";
                return LoginPolicyDecision.DENY_INACTIVE;
            }

            if (user.UserType != selectedUserType)
            {
                reason = "用户类型不匹配";
                return LoginPolicyDecision.DENY_TYPE_MISMATCH;
            }

            reason = "允许登录";
            return LoginPolicyDecision.ALLOW;
        }

        private bool IsPasswordExpired(UserInfo user)
        {
            if (user == null || !user.PasswordChangedTime.HasValue)
                return false;

            int maxAgeDays = _policy.Password.MaxPasswordAgeDays;
            if (maxAgeDays <= 0)
                return false;

            return user.PasswordChangedTime.Value.AddDays(maxAgeDays) < DateTime.Now;
        }

        private bool IsZombieAccount(UserInfo user)
        {
            if (user == null || !user.LastLoginTime.HasValue)
                return false;

            int inactiveDays = _policy.UserLifecycle.InactivityDays;
            if (inactiveDays <= 0)
                return false;

            return user.LastLoginTime.Value.AddDays(inactiveDays) < DateTime.Now;
        }
    }
}
    

