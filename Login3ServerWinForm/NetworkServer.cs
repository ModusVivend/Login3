using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

namespace Login3ServerWinForm
{
    public class NetworkServer
    {
        private TcpListener _listener;
        private bool _isRunning = false;
        private DatabaseManager _dbManager;
        private MongoDbManager _mongoManager;  // MongoDB DAC管理器
        private FileManager _fileManager;  // 文件管理器
        private UserFilePermissionsManager _userFilePermissionsManager;  // 用户文件权限管理器
        private AuthService _authService;  // 统一认证执行器
        private byte[] _capabilitySecretKey;  // Capability Token HMAC签名密钥
        private CancellationTokenSource _cancellationTokenSource;
        private int _connectedClients = 0;

        public event EventHandler<string> OnMessageReceived;
        public event EventHandler<string> OnClientConnected;
        public event EventHandler<string> OnClientDisconnected;
        public event EventHandler<int> OnClientCountChanged;

        // 临时注册数据
        private class TempRegisterData
        {
            public string Email { get; set; } = "";
            public string Phone { get; set; } = "";
            public string R { get; set; } = "";
            public int N { get; set; }
        }
        private readonly Dictionary<string, TempRegisterData> tempRegisterData = new();
        private SecurityPolicy _securityPolicy = new SecurityPolicy();

        private enum AuthorizationDecision
        {
            ALLOW,
            DENY_PENDING,
            DENY_REJECTED,
            DENY_ROLE_MISMATCH,
            DENY_LABEL_TOO_LOW,
            DENY_TYPE_MISMATCH
        }

        /// <summary>
        /// 统一授权决策引擎 — 角色+审批状态检查（原有逻辑）
        /// </summary>
        private AuthorizationDecision EvaluateAuthorization(string requestUser, string targetUser, string op, int? requestedLevel, out string reason)
        {
            return EvaluateAuthorization(requestUser, targetUser, op, requestedLevel, out reason, resourceId: null, isRead: null);
        }

        /// <summary>
        /// 统一授权决策引擎（完整版）— 角色检查 + MAC强制访问控制
        /// </summary>
        /// <param name="resourceId">资源ID，用于MAC密级检查；为null时跳过MAC</param>
        /// <param name="isRead">true=读操作(不读上), false=写操作(不写下), null=跳过MAC</param>
        private AuthorizationDecision EvaluateAuthorization(string requestUser, string targetUser, string op, int? requestedLevel, out string reason, string resourceId, bool? isRead)
        {
            reason = string.Empty;

            if (_dbManager == null)
            {
                reason = "数据库未初始化";
                return AuthorizationDecision.DENY_ROLE_MISMATCH;
            }

            var requestUserInfo = _dbManager.GetUserChallenge(requestUser);
            if (requestUserInfo == null)
            {
                reason = "请求用户不存在";
                return AuthorizationDecision.DENY_TYPE_MISMATCH;
            }

            if (requestUserInfo.ApprovalStatus == UserApprovalStatus.PENDING)
            {
                reason = "账户待审批";
                return AuthorizationDecision.DENY_PENDING;
            }

            if (requestUserInfo.ApprovalStatus == UserApprovalStatus.REJECTED)
            {
                reason = "账户已拒绝";
                return AuthorizationDecision.DENY_REJECTED;
            }

            // --- 管理类操作：角色检查 ---

            if (op == "DAC_SET_USER_ROLE")
            {
                if (requestUserInfo.UserType != UserType.SYSTEM_ADMIN
                    && requestUserInfo.UserType != UserType.SECURITY_ADMIN)
                {
                    reason = "用户类型不匹配";
                    return AuthorizationDecision.DENY_TYPE_MISMATCH;
                }
                return AuthorizationDecision.ALLOW;
            }

            if (op == "DAC_SET_USER_LABEL")
            {
                if (requestUserInfo.UserType != UserType.SECURITY_ADMIN && requestUserInfo.UserType != UserType.SYSTEM_ADMIN)
                {
                    reason = "角色不足";
                    return AuthorizationDecision.DENY_ROLE_MISMATCH;
                }
                return AuthorizationDecision.ALLOW;
            }

            if (op == "DAC_SET_SECURITY_LABEL")
            {
                var acl = _mongoManager?.GetResourceACL(targetUser);
                if (acl == null)
                {
                    reason = "资源不存在";
                    return AuthorizationDecision.DENY_ROLE_MISMATCH;
                }

                if (acl.Owner == requestUser)
                    return AuthorizationDecision.ALLOW;

                if (requestUserInfo.UserType == UserType.SECURITY_ADMIN || requestUserInfo.UserType == UserType.SYSTEM_ADMIN)
                    return AuthorizationDecision.ALLOW;

                reason = "角色不足";
                return AuthorizationDecision.DENY_ROLE_MISMATCH;
            }

            if (op == "DAC_GRANT_PERMISSION" || op == "DAC_GRANT_CAPABILITY")
            {
                if (requestUserInfo.UserType == UserType.NORMAL_USER || requestUserInfo.UserType == UserType.SECURITY_ADMIN || requestUserInfo.UserType == UserType.SYSTEM_ADMIN)
                    return AuthorizationDecision.ALLOW;

                reason = "角色不足";
                return AuthorizationDecision.DENY_ROLE_MISMATCH;
            }

            if (op == "DAC_GET_USER_INFO" || op == "GET_ALL_USERS" || op == "GET_PENDING_USERS")
            {
                return AuthorizationDecision.ALLOW;
            }

            // --- 文件/资源操作：角色放行后追加MAC检查 ---

            if (op == "FILE_CREATE" || op == "FILE_READ" || op == "FILE_EDIT" || op == "FILE_DELETE" || op == "FILE_LIST" || op == "FILE_INFO"
                || op == "FILE_PERM_LIST_ALL" || op == "FILE_PERM_ADD" || op == "FILE_PERM_REMOVE")
            {
                // 角色层面放行所有已审批用户，MAC在下面统一检查
                if (string.IsNullOrEmpty(resourceId) || !isRead.HasValue)
                    return AuthorizationDecision.ALLOW;

                if (!PerformMACCheck(requestUser, resourceId, isRead.Value, out reason))
                {
                    _mongoManager?.LogAccessAttempt(requestUser, resourceId, "", op, false, reason);
                    _dbManager?.LogAuditEvent(AuditLogType.ACCESS_DENIED, requestUser, reason, "",
                        severity: 2, resourceId: resourceId, action: op, accessGranted: false);
                    return AuthorizationDecision.DENY_LABEL_TOO_LOW;
                }
                return AuthorizationDecision.ALLOW;
            }

            // --- DAC资源访问操作 ---

            if (op == "DAC_CHECK_PERMISSION" || op == "DAC_GET_RESOURCE")
            {
                if (!string.IsNullOrEmpty(resourceId) && isRead.HasValue)
                {
                    if (!PerformMACCheck(requestUser, resourceId, isRead.Value, out reason))
                    {
                        _mongoManager?.LogAccessAttempt(requestUser, resourceId, "", op, false, reason);
                        return AuthorizationDecision.DENY_LABEL_TOO_LOW;
                    }
                }
                return AuthorizationDecision.ALLOW;
            }

            reason = "未知操作";
            return AuthorizationDecision.DENY_ROLE_MISMATCH;
        }

        /// <summary>
        /// MAC强制访问控制（Bell-LaPadula模型）
        /// DAC模式下直接放行；MAC/HYBRID模式下执行不读上/不写下检查
        /// </summary>
        private bool PerformMACCheck(string username, string resourceId, bool isRead, out string reason)
        {
            reason = string.Empty;

            // DAC模式跳过MAC
            if (_securityPolicy.Access.Mode == AccessControlMode.DAC)
                return true;

            if (_mongoManager == null)
            {
                reason = "MAC策略引擎未初始化";
                return false;
            }

            // 可信主体（系统管理员、安全管理员）绕过MAC约束
            var subjectInfo = _dbManager?.GetUserChallenge(username);
            if (subjectInfo != null && (subjectInfo.UserType == UserType.SYSTEM_ADMIN
                                     || subjectInfo.UserType == UserType.SECURITY_ADMIN))
            {
                System.Diagnostics.Debug.WriteLine($"[MAC] 可信主体 {username}({subjectInfo.UserType}) 绕过MAC");
                return true;
            }

            // 获取资源的安全标签和部门分类
            var resource = _mongoManager.GetResourceACL(resourceId);
            SecurityLabel resourceLabel;
            HashSet<string> resourceCategories;

            if (resource != null)
            {
                resourceLabel = resource.SecurityLabel;
                resourceCategories = resource.Categories ?? new HashSet<string>();
            }
            else
            {
                // 资源不在MongoDB ACL中 → 回退：以文件所有者的密级作为资源密级
                string owner = _fileManager?.GetFileOwner(resourceId);
                if (string.IsNullOrEmpty(owner))
                {
                    // 所有者也查不到 → 无MAC约束，放行
                    System.Diagnostics.Debug.WriteLine($"[MAC] 资源 {resourceId} 无ACL且无所有者信息，跳过MAC检查");
                    return true;
                }

                var ownerUser = _mongoManager.GetUser(owner);
                if (ownerUser == null)
                {
                    // 所有者不在MongoDB中 → 默认Internal密级
                    resourceLabel = SecurityLabel.Internal;
                    resourceCategories = new HashSet<string>();
                }
                else
                {
                    resourceLabel = ownerUser.SecurityLabel;
                    resourceCategories = ownerUser.Categories ?? new HashSet<string>();
                }

                System.Diagnostics.Debug.WriteLine($"[MAC] 资源 {resourceId} 不在ACL中，使用所有者 {owner} 的密级 {resourceLabel} 作为资源密级");
            }

            // 获取用户的安全标签和部门分类
            var user = _mongoManager.GetUser(username);
            SecurityLabel userLabel;
            HashSet<string> userCategories;

            if (user == null)
            {
                userLabel = SecurityLabel.Internal;
                userCategories = new HashSet<string>();
            }
            else
            {
                userLabel = user.SecurityLabel;
                userCategories = user.Categories ?? new HashSet<string>();
            }

            // 委托给已有的BLP检查逻辑
            bool allowed = _mongoManager.CheckMACPermission(
                userLabel, userCategories,
                resourceLabel, resourceCategories,
                isRead);

            if (!allowed)
            {
                reason = isRead
                    ? $"MAC拒绝读取: 用户密级({userLabel}) < 资源密级({resourceLabel})"
                    : $"MAC拒绝写入: 资源密级({resourceLabel}) < 用户密级({userLabel})";
            }

            return allowed;
        }

        public NetworkServer(DatabaseManager dbManager)
        {
            _dbManager = dbManager;
            _authService = new AuthService();
            InitCapabilitySecretKey();
            LoadSecurityPolicy();

            // 初始化MongoDB DAC管理器
            try
            {
                _mongoManager = new MongoDbManager();
                if (_mongoManager.IsConnected)
                {
                    System.Diagnostics.Debug.WriteLine("MongoDB DAC系统初始化成功");

                    // 初始化文件管理器
                    _fileManager = new FileManager(_mongoManager);
                    System.Diagnostics.Debug.WriteLine("文件管理系统初始化成功");

                    // 初始化用户文件权限管理器
                    _userFilePermissionsManager = new UserFilePermissionsManager();
                    if (_userFilePermissionsManager.IsConnected)
                    {
                        System.Diagnostics.Debug.WriteLine("用户文件权限管理系统初始化成功");
                    }
                }
                else
                {
                    System.Diagnostics.Debug.WriteLine("警告: MongoDB DAC系统未连接，DAC功能不可用");
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"MongoDB DAC初始化失败: {ex.Message}");
                _mongoManager = null;
                _fileManager = null;
                _userFilePermissionsManager = null;
            }
        }

        public SecurityPolicy GetSecurityPolicy() => _securityPolicy;

        public void ApplySecurityPolicy(SecurityPolicy policy)
        {
            _securityPolicy = policy ?? new SecurityPolicy();
            System.Diagnostics.Debug.WriteLine($"[安全策略] 已应用：PasswordMinLength={_securityPolicy.Password.MinLength}, AccessMode={_securityPolicy.Access.Mode}");
            LoadCapabilityTokens();
        }

        private bool CleanupExpiredCapabilityTokens(bool saveChanges = true)
        {
            if (!_securityPolicy.Access.EnableCapability)
                return false;

            int removed = _securityPolicy.CapabilityTokens.RemoveAll(c => c.ExpiresAt.HasValue && c.ExpiresAt.Value <= DateTime.UtcNow);
            if (removed > 0 && saveChanges)
                SaveCapabilityTokens();
            return removed > 0;
        }

        private bool HasEffectiveCapability(string resourceId, string username, CapabilityAction action, out string reason)
        {
            reason = string.Empty;

            if (!_securityPolicy.Access.EnableCapability)
            {
                reason = "capability未启用";
                return false;
            }

            CleanupExpiredCapabilityTokens();

            var token = _securityPolicy.CapabilityTokens.Find(c =>
                string.Equals(c.ResourceId, resourceId, StringComparison.OrdinalIgnoreCase) &&
                string.Equals(c.GrantedTo, username, StringComparison.OrdinalIgnoreCase) &&
                c.Action == action);

            if (token == null)
            {
                reason = "capability不存在";
                return false;
            }

            if (token.ExpiresAt.HasValue && token.ExpiresAt.Value <= DateTime.UtcNow)
            {
                reason = "capability已过期";
                return false;
            }

            if (!token.Verify(_capabilitySecretKey))
            {
                reason = "capability签名无效";
                return false;
            }

            return true;
        }

        private void AddCapabilityToken(string resourceId, string username, CapabilityAction action, int ttlDays)
        {
            if (!_securityPolicy.Access.EnableCapability)
                return;

            CleanupExpiredCapabilityTokens();

            var token = new CapabilityToken
            {
                ResourceId = resourceId,
                GrantedTo = username,
                Action = action,
                GrantedAt = DateTime.UtcNow,
                ExpiresAt = DateTime.UtcNow.AddDays(ttlDays)
            };
            token.Sign(_capabilitySecretKey);
            _securityPolicy.CapabilityTokens.Add(token);

            SaveCapabilityTokens();
        }

        private void RemoveCapabilityToken(string resourceId, string username, CapabilityAction action)
        {
            if (!_securityPolicy.Access.EnableCapability)
                return;

            _securityPolicy.CapabilityTokens.RemoveAll(c =>
                string.Equals(c.ResourceId, resourceId, StringComparison.OrdinalIgnoreCase) &&
                string.Equals(c.GrantedTo, username, StringComparison.OrdinalIgnoreCase) &&
                c.Action == action);

            SaveCapabilityTokens();
        }

        private void InitCapabilitySecretKey()
        {
            string keyPath = ResolveCapabilityKeyPath();
            if (File.Exists(keyPath))
            {
                _capabilitySecretKey = File.ReadAllBytes(keyPath);
                System.Diagnostics.Debug.WriteLine("[Capability] 已加载签名密钥");
            }
            else
            {
                _capabilitySecretKey = new byte[32];
                using var rng = System.Security.Cryptography.RandomNumberGenerator.Create();
                rng.GetBytes(_capabilitySecretKey);
                File.WriteAllBytes(keyPath, _capabilitySecretKey);
                System.Diagnostics.Debug.WriteLine("[Capability] 已生成新签名密钥");
            }
        }

        private string ResolveCapabilityKeyPath()
        {
            return Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "capability_key.bin");
        }

        private string ResolveCapabilityTokenPath()
        {
            string baseDir = AppDomain.CurrentDomain.BaseDirectory;
            return Path.Combine(baseDir, "capability_tokens.txt");
        }

        private void LoadCapabilityTokens()
        {
            if (!_securityPolicy.Access.EnableCapability)
                return;

            string path = ResolveCapabilityTokenPath();
            if (!File.Exists(path))
                return;

            var lines = File.ReadAllLines(path);
            int startIndex = 0;
            bool verifySignatures = false;
            if (lines.Length > 0 && lines[0].StartsWith("VERSION|", StringComparison.OrdinalIgnoreCase))
            {
                startIndex = 1;
                if (lines[0].Trim() == "VERSION|2") verifySignatures = true;
            }

            for (int i = startIndex; i < lines.Length; i++)
            {
                var line = lines[i];
                if (string.IsNullOrWhiteSpace(line) || line.TrimStart().StartsWith("#"))
                    continue;

                var parts = line.Split('|');
                if (parts.Length < 5)
                    continue;

                if (!Enum.TryParse(parts[2], out CapabilityAction action))
                    continue;

                if (!DateTime.TryParse(parts[3], out DateTime grantedAt))
                    continue;

                DateTime? expiresAt = null;
                if (!string.IsNullOrWhiteSpace(parts[4]) && DateTime.TryParse(parts[4], out DateTime parsedExpiresAt))
                    expiresAt = parsedExpiresAt;

                string signature = parts.Length >= 6 ? parts[5] : string.Empty;

                var token = new CapabilityToken
                {
                    ResourceId = parts[0],
                    GrantedTo = parts[1],
                    Action = action,
                    GrantedAt = grantedAt,
                    ExpiresAt = expiresAt,
                    Signature = signature
                };

                if (verifySignatures && !token.Verify(_capabilitySecretKey))
                {
                    System.Diagnostics.Debug.WriteLine($"[Capability] 签名无效，丢弃token: {token.ResourceId} -> {token.GrantedTo}");
                    continue;
                }

                _securityPolicy.CapabilityTokens.Add(token);
            }

            if (CleanupExpiredCapabilityTokens())
                SaveCapabilityTokens();
        }

        private void SaveCapabilityTokens()
        {
            if (!_securityPolicy.Access.EnableCapability)
                return;

            CleanupExpiredCapabilityTokens(false);

            string path = ResolveCapabilityTokenPath();
            var lines = new List<string>();
            lines.Add("VERSION|2");
            foreach (var token in _securityPolicy.CapabilityTokens)
            {
                token.Sign(_capabilitySecretKey);
                lines.Add($"{token.ResourceId}|{token.GrantedTo}|{token.Action}|{token.GrantedAt:o}|{(token.ExpiresAt.HasValue ? token.ExpiresAt.Value.ToString("o") : string.Empty)}|{token.Signature}");
            }

            File.WriteAllLines(path, lines);
        }

        private int _policyVersion = 0;

        private void LoadSecurityPolicy()
        {
            string path = ResolveSecurityPolicyPath();
            if (string.IsNullOrEmpty(path) || !File.Exists(path))
            {
                System.Diagnostics.Debug.WriteLine("[安全策略] 未找到 security_policy.txt，使用默认策略");
                ApplySecurityPolicy(new SecurityPolicy());
                return;
            }

            System.Diagnostics.Debug.WriteLine($"[安全策略] 从文件加载: {path}");
            var policy = new SecurityPolicy();
            var lines = File.ReadAllLines(path);
            foreach (var line in lines)
            {
                if (string.IsNullOrWhiteSpace(line) || line.TrimStart().StartsWith("#"))
                {
                    // 解析版本号: # version=N timestamp
                    if (line.TrimStart().StartsWith("# version=", StringComparison.OrdinalIgnoreCase))
                    {
                        var vPart = line.TrimStart().Substring(10).Split(' ');
                        if (vPart.Length >= 2 && vPart[0].Length > 0) int.TryParse(vPart[0], out _policyVersion);
                    }
                    continue;
                }

                var parts = line.Split('=', 2);
                if (parts.Length != 2)
                    continue;

                string key = parts[0].Trim().ToLower();
                string value = parts[1].Trim();

                if (key == "password.minlength") policy.Password.MinLength = int.Parse(value);
                else if (key == "password.requireuppercase") policy.Password.RequireUppercase = value.Equals("true", StringComparison.OrdinalIgnoreCase);
                else if (key == "password.requirelowercase") policy.Password.RequireLowercase = value.Equals("true", StringComparison.OrdinalIgnoreCase);
                else if (key == "password.requiredigit") policy.Password.RequireDigit = value.Equals("true", StringComparison.OrdinalIgnoreCase);
                else if (key == "password.requirespecial") policy.Password.RequireSpecial = value.Equals("true", StringComparison.OrdinalIgnoreCase);
                else if (key == "password.maxpasswordagedays") policy.Password.MaxPasswordAgeDays = int.Parse(value);
                else if (key == "user.maxfailedattempts") policy.UserLifecycle.MaxFailedAttempts = int.Parse(value);
                else if (key == "user.lockoutminutes") policy.UserLifecycle.LockoutMinutes = int.Parse(value);
                else if (key == "user.inactivitydays") policy.UserLifecycle.InactivityDays = int.Parse(value);
                else if (key == "crypto.hashalgorithm") policy.Crypto.HashAlgorithm = value;
                else if (key == "crypto.useonetimepassword") policy.Crypto.UseOneTimePassword = value.Equals("true", StringComparison.OrdinalIgnoreCase);
                else if (key == "access.mode") policy.SetAccessMode(
                    value.Equals("dac", StringComparison.OrdinalIgnoreCase) ? AccessControlMode.DAC :
                    value.Equals("mac", StringComparison.OrdinalIgnoreCase) ? AccessControlMode.MAC :
                    value.Equals("hybrid", StringComparison.OrdinalIgnoreCase) ? AccessControlMode.HYBRID :
                    AccessControlMode.DAC);
                else if (key == "access.defaultdeny") policy.Access.DefaultDeny = value.Equals("true", StringComparison.OrdinalIgnoreCase);
                else if (key == "access.enablecapability") policy.Access.EnableCapability = value.Equals("true", StringComparison.OrdinalIgnoreCase);
            }

            ApplySecurityPolicy(policy);
        }

        /// <summary>
        /// 保存安全策略并创建历史快照
        /// </summary>
        public void SaveSecurityPolicy(SecurityPolicy policy)
        {
            if (policy == null) return;

            string path = ResolveSecurityPolicyPath();
            if (string.IsNullOrEmpty(path))
                path = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "security_policy.txt");

            // 备份当前版本
            if (_policyVersion > 0 && File.Exists(path))
            {
                string backup = Path.Combine(
                    Path.GetDirectoryName(path) ?? ".",
                    $"security_policy.v{_policyVersion}.bak");
                File.Copy(path, backup, overwrite: true);
                System.Diagnostics.Debug.WriteLine($"[策略版本] 策略v{_policyVersion}已备份到 {backup}");
            }

            _policyVersion++;
            var now = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss");

            var lines = new List<string>();
            lines.Add($"# version={_policyVersion} {now}");
            lines.Add("");
            lines.Add($"password.minlength={policy.Password.MinLength}");
            lines.Add($"password.requireuppercase={policy.Password.RequireUppercase.ToString().ToLower()}");
            lines.Add($"password.requirelowercase={policy.Password.RequireLowercase.ToString().ToLower()}");
            lines.Add($"password.requiredigit={policy.Password.RequireDigit.ToString().ToLower()}");
            lines.Add($"password.requirespecial={policy.Password.RequireSpecial.ToString().ToLower()}");
            lines.Add($"password.maxpasswordagedays={policy.Password.MaxPasswordAgeDays}");
            lines.Add($"user.maxfailedattempts={policy.UserLifecycle.MaxFailedAttempts}");
            lines.Add($"user.lockoutminutes={policy.UserLifecycle.LockoutMinutes}");
            lines.Add($"user.inactivitydays={policy.UserLifecycle.InactivityDays}");
            lines.Add($"crypto.hashalgorithm={policy.Crypto.HashAlgorithm}");
            lines.Add($"crypto.useonetimepassword={policy.Crypto.UseOneTimePassword.ToString().ToLower()}");
            lines.Add($"access.mode={policy.Access.Mode.ToString().ToLower()}");
            lines.Add($"access.defaultdeny={policy.Access.DefaultDeny.ToString().ToLower()}");
            lines.Add($"access.enablecapability={policy.Access.EnableCapability.ToString().ToLower()}");

            File.WriteAllLines(path, lines);
            System.Diagnostics.Debug.WriteLine($"[策略版本] 策略v{_policyVersion}已保存");
        }

        /// <summary>
        /// 回滚到指定版本
        /// </summary>
        public bool RollbackPolicy(int version)
        {
            string backupDir = Path.GetDirectoryName(ResolveSecurityPolicyPath()) ??
                AppDomain.CurrentDomain.BaseDirectory;
            string backup = Path.Combine(backupDir, $"security_policy.v{version}.bak");

            if (!File.Exists(backup))
            {
                System.Diagnostics.Debug.WriteLine($"[策略版本] 版本v{version}的备份不存在: {backup}");
                return false;
            }

            string mainPath = ResolveSecurityPolicyPath();
            if (string.IsNullOrEmpty(mainPath))
                mainPath = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "security_policy.txt");

            File.Copy(backup, mainPath, overwrite: true);
            System.Diagnostics.Debug.WriteLine($"[策略版本] 已回滚到v{version}");
            LoadSecurityPolicy();
            return true;
        }

        /// <summary>
        /// 列出所有可回滚的版本
        /// </summary>
        public List<int> ListPolicyVersions()
        {
            var versions = new List<int>();
            string dir = Path.GetDirectoryName(ResolveSecurityPolicyPath()) ??
                AppDomain.CurrentDomain.BaseDirectory;

            foreach (var file in Directory.GetFiles(dir, "security_policy.v*.bak"))
            {
                var name = Path.GetFileNameWithoutExtension(file); // security_policy.v3
                var vPart = name.Replace("security_policy.v", "");
                if (int.TryParse(vPart, out int v))
                    versions.Add(v);
            }
            versions.Sort();
            return versions;
        }

        // 兼容你原来的调用方式
        public async void Start()
        {
            await StartAsync(8080);
        }

        public async Task<bool> StartAsync(int port = 8080)
        {
            try
            {
                if (_isRunning) return true;

                _cancellationTokenSource = new CancellationTokenSource();
                _listener = new TcpListener(IPAddress.Any, port);
                _listener.Start(100);
                _isRunning = true;

                OnMessageReceived?.Invoke(this, $"服务器启动成功！监听 0.0.0.0:{port}");
                _ = Task.Run(AcceptClientsAsync, _cancellationTokenSource.Token);
                return true;
            }
            catch (Exception ex)
            {
                OnMessageReceived?.Invoke(this, $"启动失败: {ex.Message}");
                return false;
            }
        }

        private async void AcceptClientsAsync()
        {
            System.Diagnostics.Debug.WriteLine("[服务器] 开始监听客户端连接...");
            while (_isRunning)
            {
                try
                {
                    TcpClient client = await _listener.AcceptTcpClientAsync();
                    string ip = ((IPEndPoint)client.Client.RemoteEndPoint).Address.ToString();
                    System.Diagnostics.Debug.WriteLine($"[服务器] 接受新客户端连接: IP={ip}");

                    Interlocked.Increment(ref _connectedClients);
                    System.Diagnostics.Debug.WriteLine($"[服务器] 当前连接数: {_connectedClients}");
                    OnClientCountChanged?.Invoke(this, _connectedClients);
                    OnClientConnected?.Invoke(this, ip);

                    System.Diagnostics.Debug.WriteLine($"[服务器] 启动客户端处理任务: IP={ip}");
                    _ = Task.Run(() => HandleClientAsync(client, ip));
                }
                catch (Exception ex)
                {
                    if (_isRunning) // 仅在服务器运行时记录异常
                    {
                        System.Diagnostics.Debug.WriteLine($"[服务器] 接受客户端连接异常: {ex.Message}");
                    }
                }
            }
            System.Diagnostics.Debug.WriteLine("[服务器] 停止监听客户端连接");
        }

        private async Task HandleClientAsync(TcpClient client, string clientIp)
        {
            System.Diagnostics.Debug.WriteLine($"[客户端处理] 开始处理客户端连接: IP={clientIp}");
            NetworkStream stream = client.GetStream();
            byte[] buffer = new byte[8192];
            string pending = "";

            try
            {
                System.Diagnostics.Debug.WriteLine($"[客户端处理] 等待接收数据: IP={clientIp}");
                while (_isRunning && client.Connected)
                {
                    int read = await stream.ReadAsync(buffer, 0, buffer.Length);
                    if (read == 0)
                    {
                        System.Diagnostics.Debug.WriteLine($"[客户端处理] 客户端断开连接: IP={clientIp}");
                        break;
                    }

                    System.Diagnostics.Debug.WriteLine($"[客户端处理] 接收到数据: 字节数={read}, IP={clientIp}");
                    pending += Encoding.UTF8.GetString(buffer, 0, read);
                    int idx;
                    while ((idx = pending.IndexOf('\n')) >= 0)
                    {
                        string line = pending.Substring(0, idx).Trim();
                        pending = pending.Substring(idx + 1);

                        if (!string.IsNullOrEmpty(line))
                        {
                            System.Diagnostics.Debug.WriteLine($"[客户端处理] 处理命令: {line}, IP={clientIp}");
                            string resp = ProcessCommand(line);
                            if (!string.IsNullOrEmpty(resp))
                            {
                                System.Diagnostics.Debug.WriteLine($"[客户端处理] 发送响应: {resp.Trim()}, IP={clientIp}");
                                byte[] data = Encoding.UTF8.GetBytes(resp);
                                await stream.WriteAsync(data, 0, data.Length);
                            }
                        }
                    }
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[客户端处理] 异常: {ex.Message}, IP={clientIp}");
            }
            finally
            {
                System.Diagnostics.Debug.WriteLine($"[客户端处理] 关闭连接: IP={clientIp}");
                client.Close();
                Interlocked.Decrement(ref _connectedClients);
                System.Diagnostics.Debug.WriteLine($"[客户端处理] 当前连接数: {_connectedClients}");
                OnClientCountChanged?.Invoke(this, _connectedClients);
                OnClientDisconnected?.Invoke(this, clientIp);
            }
        }

        // 兼容你原来的 ClientCount 属性
        public int ClientCount => _connectedClients;

        // 兼容你原来的 GetStatus 方法
        public string GetStatus()
        {
            return _isRunning ? $"运行中，连接数: {_connectedClients}" : "已停止";
        }

        private string ResolveSecurityPolicyPath()
        {
            string baseDirectory = AppContext.BaseDirectory;
            string[] candidates =
            {
                Path.Combine(baseDirectory, "security_policy.txt"),
                Path.Combine(Directory.GetCurrentDirectory(), "security_policy.txt"),
                Path.Combine(baseDirectory, "..", "..", "..", "security_policy.txt")
            };

            foreach (string candidate in candidates)
            {
                string fullPath = Path.GetFullPath(candidate);
                if (File.Exists(fullPath))
                    return fullPath;
            }

            return string.Empty;
        }

        private bool IsPasswordExpired(UserInfo user)
        {
            if (user?.PasswordChangedTime == null)
            {
                System.Diagnostics.Debug.WriteLine("[密码过期检查] PasswordChangedTime为空，未过期");
                return false;
            }

            DateTime expireAt = user.PasswordChangedTime.Value.AddDays(_securityPolicy.Password.MaxPasswordAgeDays);
            bool expired = expireAt < DateTime.Now;
            System.Diagnostics.Debug.WriteLine($"[密码过期检查] 用户={user.Username}, PasswordChangedTime={user.PasswordChangedTime:yyyy-MM-dd HH:mm:ss}, MaxAgeDays={_securityPolicy.Password.MaxPasswordAgeDays}, ExpireAt={expireAt:yyyy-MM-dd HH:mm:ss}, Now={DateTime.Now:yyyy-MM-dd HH:mm:ss}, Expired={expired}");
            return expired;
        }

        private bool IsZombieAccount(UserInfo user)
        {
            if (user == null)
                return false;

            DateTime? lastActive = user.LastActivityTime ?? user.LastLoginTime;
            if (lastActive == null)
                return false;

            return lastActive.Value.AddDays(_securityPolicy.UserLifecycle.InactivityDays) < DateTime.Now;
        }

        private string ProcessCommand(string cmd)
        {
            string[] p = cmd.Split('|');
            string op = p[0];

            try
            {
                // 添加对GET_LOGIN_CHALLENGES命令的支持
                if (op == "GET_LOGIN_CHALLENGES")
                {
                    string username = p[1];
                    var userInfo = _dbManager.GetUserChallenge(username);

                    if (userInfo != null)
                    {
                        int currentN = userInfo.PasswordChallengeN;
                        string currentR = userInfo.PasswordChallengeR;

                        // 直接返回当前的挑战值，不需要在此处刷新
                        // 注意：刷新逻辑应该在登录成功后执行，而不是在获取挑战值时

                        // 将调试信息发送到UI界面显示
                        System.Diagnostics.Debug.WriteLine("========================================");
                        System.Diagnostics.Debug.WriteLine($"[获取挑战值] 用户: {username}");
                        System.Diagnostics.Debug.WriteLine($"返回的挑战值 N = {currentN}");
                        System.Diagnostics.Debug.WriteLine($"返回的挑战值 R = {currentR}");
                        System.Diagnostics.Debug.WriteLine("========================================");

                        // 返回挑战值给客户端（统一使用\n\n作为结尾）
                        return $"CHALLENGES|{currentN}|{currentR}\n\n";
                    }
                    else
                    {
                        System.Diagnostics.Debug.WriteLine($"[获取挑战值] 用户不存在: {username}");
                        return "ERROR|UserNotFound\n\n";
                    }
                }

                if (op == "REGISTER_CHECK")
                {
                    string user = p[1], email = p[2], phone = p.Length > 3 ? p[3] : "";
                    bool u = _dbManager.IsUsernameExists(user);
                    bool e = _dbManager.IsEmailExists(email);
                    bool ph = !string.IsNullOrEmpty(phone) && _dbManager.IsPhoneExists(phone);

                    if (!u && !e && !ph)
                    {
                        string r = Guid.NewGuid().ToString("N")[..32];
                        tempRegisterData[user] = new TempRegisterData { Email = email, Phone = phone, R = r, N = 1000 };
                        return $"REGISTER_CHALLENGE|1000|{r}\n\n";
                    }
                    List<string> err = new();
                    if (u) err.Add("username");
                    if (e) err.Add("email");
                    if (ph) err.Add("phone");
                    return "INVALID|" + string.Join("|", err) + "\n\n";
                }

                if (op == "REGISTER_FINAL")
                {
                    string user = p[1];
                    string clientSentHash = p[2]; // 这就是客户端计算的 H^1000(pwd + r)

                    // 检查临时注册数据
                    if (!tempRegisterData.TryGetValue(user, out var data))
                    {
                        System.Diagnostics.Debug.WriteLine($"[REGISTER_FINAL] 失败：临时数据过期 - 用户: {user}");
                        return "ERROR|Expired\n\n";
                    }

                    // 🔐 Lamport机制：服务器对客户端发来的 H^1000(pwd+r) 再哈希一次
                    // 存储 H^1001(pwd+r)，这样登录时可以验证 H(客户端哈希) == 服务器存储的哈希
                    string hashToStoreInDB = _authService.HashForStorage(clientSentHash);  // H^1001(pwd + r)

                    System.Diagnostics.Debug.WriteLine("========================================");
                    System.Diagnostics.Debug.WriteLine($"[注册最终验证 - Lamport机制] 用户: {user}");
                    System.Diagnostics.Debug.WriteLine($"客户端发来的哈希 H^1000(pwd + r) = {clientSentHash}");
                    System.Diagnostics.Debug.WriteLine($"服务器存储 H^1001(pwd + r)        = {hashToStoreInDB}");
                    System.Diagnostics.Debug.WriteLine($"挑战值 N = {data.N}, R = {data.R}");
                    System.Diagnostics.Debug.WriteLine("========================================");

                    // 直接写入数据库
                    bool ok = _dbManager.RegisterUserWithChallenge(
                        user, data.Email, data.Phone, hashToStoreInDB, data.N, data.R);

                    // 清理临时数据
                    tempRegisterData.Remove(user);

                    if (ok)
                    {
                        _dbManager.LogAuditEvent(AuditLogType.USER_REGISTERED, user, "注册成功");
                        System.Diagnostics.Debug.WriteLine($"[注册成功] 用户 {user} 已写入数据库");
                        return "SUCCESS|OK\n\n";
                    }
                    else
                    {
                        System.Diagnostics.Debug.WriteLine($"[注册失败] 数据库写入失败 - 用户: {user}");
                        return "ERROR|Failed\n\n";
                    }
                }

                if (op == "FORGOT_PASSWORD")
                {
                    // FORGOT_PASSWORD|username|email|newPassword
                    if (p.Length < 4)
                        return "ERROR|InvalidFormat\n\n";

                    string username = p[1];
                    string email = p[2];
                    string newPasswordHash = p[3];  // 客户端发来的 H^1000(newPwd + newR)

                    var userInfo = _dbManager.GetUserChallenge(username);
                    if (userInfo == null || userInfo.Email != email)
                    {
                        System.Diagnostics.Debug.WriteLine($"[FORGOT_PASSWORD] 失败：用户不存在或邮箱不匹配 - 用户: {username}");
                        return "ERROR|Invalid\n\n";
                    }

                    // 生成新的挑战值
                    string newR = Guid.NewGuid().ToString("N")[..32];
                    int newN = 1000;

                    // 🔐 Lamport机制：对客户端发来的 H^1000(newPwd+newR) 再哈希一次
                    string hashToStore = _authService.HashForStorage(newPasswordHash);  // H^1001(newPwd + newR)

                    // 更新密码和挑战值（重置为N为1000）
                    bool ok = _dbManager.UpdatePasswordAndResetChallenge(username, hashToStore, newR, newN);

                    System.Diagnostics.Debug.WriteLine("========================================");
                    System.Diagnostics.Debug.WriteLine($"[忘记密码重置 - Lamport机制] 用户: {username}");
                    System.Diagnostics.Debug.WriteLine($"客户端发来的 H^1000(newPwd + newR) = {newPasswordHash}");
                    System.Diagnostics.Debug.WriteLine($"服务器存储 H^1001(newPwd + newR)   = {hashToStore}");
                    System.Diagnostics.Debug.WriteLine($"挑战值N已重置为 {newN}, R={newR}");
                    System.Diagnostics.Debug.WriteLine($"执行结果: {(ok ? "\u6210\u529f" : "\u5931\u8d25")}");
                    System.Diagnostics.Debug.WriteLine("========================================");

                    if (ok)
                    {
                        _dbManager.LogAuditEvent(AuditLogType.PASSWORD_RESET_SUCCESS, username, "通过邀清密码重置成功");
                        return "SUCCESS|OK\n\n";
                    }
                    else
                    {
                        return "ERROR|Failed\n\n";
                    }
                }

                if (op == "FORGOT_PHONE")
                {
                    // FORGOT_PHONE|username|phone|newPassword
                    if (p.Length < 4)
                        return "ERROR|InvalidFormat\n\n";

                    string username = p[1];
                    string phone = p[2];
                    string newPasswordHash = p[3];  // 客户端发来的 H^1000(newPwd + newR)

                    var userInfo = _dbManager.GetUserChallenge(username);
                    if (userInfo == null || userInfo.Phone != phone)
                    {
                        System.Diagnostics.Debug.WriteLine($"[FORGOT_PHONE] 失败：用户不存在或手机号不匹配 - 用户: {username}");
                        return "ERROR|Invalid\n\n";
                    }

                    // 生成2个新的挑战值
                    string newR = Guid.NewGuid().ToString("N")[..32];
                    int newN = 1000;

                    // 🔐 Lamport机制：对客户端发来的 H^1000(newPwd+newR) 再哈希一次
                    string hashToStore = _authService.HashForStorage(newPasswordHash);  // H^1001(newPwd + newR)

                    // 更新密码和挑战值（重置为N为1000）
                    bool ok = _dbManager.UpdatePasswordAndResetChallenge(username, hashToStore, newR, newN);

                    System.Diagnostics.Debug.WriteLine("========================================");
                    System.Diagnostics.Debug.WriteLine($"[忘记密码重置 - Lamport机制] 用户: {username}");
                    System.Diagnostics.Debug.WriteLine($"客户端发来的 H^1000(newPwd + newR) = {newPasswordHash}");
                    System.Diagnostics.Debug.WriteLine($"服务器存储 H^1001(newPwd + newR)   = {hashToStore}");
                    System.Diagnostics.Debug.WriteLine($"挑战值N已重置为 {newN}, R={newR}");
                    System.Diagnostics.Debug.WriteLine($"执行结果: {(ok ? "\u6210\u529f" : "\u5931\u8d25")}");
                    System.Diagnostics.Debug.WriteLine("========================================");

                    if (ok)
                    {
                        _dbManager.LogAuditEvent(AuditLogType.PASSWORD_RESET_SUCCESS, username, "通过手机号重置密码成功");
                        return "SUCCESS|OK\n\n";
                    }
                    else
                    {
                        return "ERROR|Failed\n\n";
                    }
                }

                if (op == "LOGIN")
                {
                    if (p.Length < 3)
                        return "ERROR|InvalidFormat\n\n";

                    string user = p[1];
                    string clientHash = p[2];

                    var info = _dbManager.GetUserChallenge(user);
                    if (info == null)
                        return "ERROR|NotFound\n\n";

                    string policyReason;
                    var policyDecision = _dbManager.EvaluateLoginPolicy(user, info.UserType, out policyReason);
                    if (policyDecision != DatabaseManager.LoginPolicyDecision.ALLOW)
                    {
                        string failureCode = policyDecision switch
                        {
                            DatabaseManager.LoginPolicyDecision.DENY_PENDING => "PENDING",
                            DatabaseManager.LoginPolicyDecision.DENY_REJECTED => "REJECTED",
                            DatabaseManager.LoginPolicyDecision.DENY_LOCKED => "LOCKED",
                            DatabaseManager.LoginPolicyDecision.DENY_EXPIRED => "MUST_CHANGE_PASSWORD",
                            DatabaseManager.LoginPolicyDecision.DENY_INACTIVE => "INACTIVE_ACCOUNT",
                            DatabaseManager.LoginPolicyDecision.DENY_TYPE_MISMATCH => "TYPE_MISMATCH",
                            DatabaseManager.LoginPolicyDecision.DENY_NOT_FOUND => "NotFound",
                            _ => "Wrong"
                        };

                        _dbManager.LogAuditEvent(AuditLogType.USER_LOGIN_FAILED, user, policyReason);
                        return $"FAILED|{failureCode}\n\n";
                    }

                    // 🔐 关键检查：当N≤2时，拒绝登录，要求修改密码
                    int currentN = info.PasswordChallengeN;
                    if (currentN <= 2)
                    {
                        System.Diagnostics.Debug.WriteLine($"[挑战值耗尽] 用户 {user} N={currentN}≤2，拒绝登录，必须修改密码");
                        _dbManager.LogAuditEvent(AuditLogType.USER_LOGIN_FAILED, user, $"N值耗尽(N={currentN})，拒绝登录，需要修改密码");

                        // 返回特殊错误码，告诉客户端必须修改密码
                        return "FAILED|MUST_CHANGE_PASSWORD\n\n";
                    }

                    System.Diagnostics.Debug.WriteLine("========================================");
                    System.Diagnostics.Debug.WriteLine($"[登录验证] 用户: {user}");
                    System.Diagnostics.Debug.WriteLine($"客户端发来的哈希 = {clientHash}");
                    System.Diagnostics.Debug.WriteLine($"数据库存储的哈希 = {info.Password}");
                    System.Diagnostics.Debug.WriteLine($"当前 N           = {info.PasswordChallengeN}");
                    System.Diagnostics.Debug.WriteLine("========================================");

                    string verifyReason;
                    bool loginSuccess = _authService.VerifyHash(clientHash, info, out verifyReason);
                    System.Diagnostics.Debug.WriteLine(loginSuccess ? "[Lamport验证] 验证成功" : $"[Lamport验证] 验证失败 - {verifyReason}");

                    if (!loginSuccess)
                    {
                        _dbManager.IncrementFailedLogin(user, _securityPolicy.UserLifecycle.MaxFailedAttempts);
                        _dbManager.LogAuditEvent(AuditLogType.USER_LOGIN_FAILED, user, "密码错误");
                        return "FAILED|Wrong\n\n";
                    }

                    _dbManager.UpdateLoginSuccessState(user);

                    // ====================== 登录成功 ======================
                    _dbManager.LogAuditEvent(AuditLogType.USER_LOGIN_SUCCESS, user, "登录成功");

                    string currentR = info.PasswordChallengeR;

                    // 🐞 调试日志：输出currentN的值和类型
                    System.Diagnostics.Debug.WriteLine("========================================");
                    System.Diagnostics.Debug.WriteLine($"[登录成功后处理] 用户: {user}");
                    System.Diagnostics.Debug.WriteLine($"currentN 的值 = {currentN}");
                    System.Diagnostics.Debug.WriteLine($"currentN 的类型 = {currentN.GetType()}");
                    System.Diagnostics.Debug.WriteLine($"currentN - 1 = {currentN - 1}");
                    System.Diagnostics.Debug.WriteLine($"(currentN - 1) 的类型 = {(currentN - 1).GetType()}");
                    System.Diagnostics.Debug.WriteLine("========================================");

                    // 🔐 Lamport机制：登录成功后，更新服务器存储的哈希
                    // 服务器存储客户端发来的哈希（H^N），下次登录时验证 H(H^{N-1}) == H^N
                    string nextVerifier = clientHash; // 这就是 H^N(pwd + r)

                    // 正常消耗一次 N，R保持不变
                    _dbManager.UpdateUserChallenge(user, nextVerifier, currentN - 1, currentR);

                    System.Diagnostics.Debug.WriteLine($"[正常登录] 用户 {user} 剩余 N = {currentN - 1}，R保持不变");

                    // 🔧 关键修复：返回用户类型，让客户端能正确匹配
                    // 格式：SUCCESS|OK|UserType
                    int userTypeValue = (int)info.UserType;
                    return $"SUCCESS|OK|{userTypeValue}\n\n";
                }

                // 🔧 新增：VERIFY_PASSWORD 命令 - 用于修改密码时验证当前密码
                // 格式：VERIFY_PASSWORD|username|Hash^N(password)
                if (op == "VERIFY_PASSWORD")
                {
                    if (p.Length < 3)
                        return "ERROR|InvalidFormat\n\n";

                    string user = p[1];
                    string clientHash = p[2];

                    var info = _dbManager.GetUserChallenge(user);
                    if (info == null)
                        return "ERROR|NotFound\n\n";

                    System.Diagnostics.Debug.WriteLine("========================================");
                    System.Diagnostics.Debug.WriteLine($"[VERIFY_PASSWORD] 用户: {user}");
                    System.Diagnostics.Debug.WriteLine($"客户端发来的哈希 = {clientHash}");
                    System.Diagnostics.Debug.WriteLine($"数据库存储的哈希 = {info.Password}");
                    System.Diagnostics.Debug.WriteLine($"当前 N = {info.PasswordChallengeN}");

                    string verifyReason;
                    bool verified = _authService.VerifyHash(clientHash, info, out verifyReason);
                    System.Diagnostics.Debug.WriteLine($"验证结果: {(verified ? "成功" : "失败")}{(verified ? "" : $" - {verifyReason}")}");
                    System.Diagnostics.Debug.WriteLine("========================================");

                    if (verified)
                    {
                        _dbManager.LogAuditEvent(AuditLogType.PASSWORD_RESET_SUCCESS, user, "修改密码 - 当前密码验证成功");
                        return "VERIFIED|OK\n\n";
                    }
                    else
                    {
                        _dbManager.LogAuditEvent(AuditLogType.PASSWORD_RESET_FAILED, user, "修改密码 - 当前密码验证失败");
                        return "FAILED|Wrong\n\n";
                    }
                }

                // 🔧 新增：CHANGE_PASSWORD 命令 - 用于修改密码
                // 格式：CHANGE_PASSWORD|username|Hash^1000(newPassword+newR)|newR|newN
                if (op == "CHANGE_PASSWORD")
                {
                    if (p.Length < 5)
                        return "ERROR|InvalidFormat\n\n";

                    string user = p[1];
                    string clientHash = p[2];  // H^1000(newPassword + newR)
                    string newR = p[3];
                    int newN = int.Parse(p[4]);

                    var userInfo = _dbManager.GetUserChallenge(user);
                    if (userInfo == null)
                        return "ERROR|NotFound\n\n";

                    // 🔐 Lamport机制：对客户端发来的 H^1000 再哈希一次
                    string hashToStore = _authService.HashForStorage(clientHash);  // H^1001(newPassword + newR)

                    System.Diagnostics.Debug.WriteLine("========================================");
                    System.Diagnostics.Debug.WriteLine($"[CHANGE_PASSWORD - Lamport机制] 用户: {user}");
                    System.Diagnostics.Debug.WriteLine($"客户端发来的 H^1000(newPwd + newR) = {clientHash}");
                    System.Diagnostics.Debug.WriteLine($"服务器存储 H^1001(newPwd + newR)   = {hashToStore}");
                    System.Diagnostics.Debug.WriteLine($"新挑战值 N = {newN}, R = {newR}");
                    System.Diagnostics.Debug.WriteLine("========================================");

                    // 更新密码和挑战值
                    bool ok = _dbManager.UpdatePasswordAndResetChallenge(user, hashToStore, newR, newN);

                    if (ok)
                    {
                        _dbManager.LogAuditEvent(AuditLogType.PASSWORD_RESET_SUCCESS, user, "修改密码成功");
                        System.Diagnostics.Debug.WriteLine($"[CHANGE_PASSWORD] 用户 {user} 修改密码成功");
                        return "SUCCESS|OK\n\n";
                    }
                    else
                    {
                        _dbManager.LogAuditEvent(AuditLogType.PASSWORD_RESET_FAILED, user, "修改密码失败");
                        System.Diagnostics.Debug.WriteLine($"[CHANGE_PASSWORD] 用户 {user} 修改密码失败");
                        return "ERROR|Failed\n\n";
                    }
                }

                // ========== 文件管理命令 ==========

                // 创建文件
                if (op == "FILE_CREATE")
                {
                    if (p.Length < 4 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string fileName = p[1];
                    string owner = p[2];
                    string content = p[3];

                    // BLP: 文件创建时，密级自动设为创建者的密级（*-property: 只能创建≥自己密级的对象）
                    SecurityLabel ownerLabel = SecurityLabel.Internal;
                    if (_mongoManager != null)
                    {
                        var ownerUser = _mongoManager.GetUser(owner);
                        ownerLabel = ownerUser?.SecurityLabel ?? SecurityLabel.Internal;
                    }
                    System.Diagnostics.Debug.WriteLine($"[BLP创建] 用户 {owner}({ownerLabel}) 创建文件 {fileName}，密级={ownerLabel}");

                    bool success = _fileManager.CreateFile(fileName, content, owner, out string fileId);
                    if (success && _mongoManager != null)
                    {
                        // 自动在MongoDB ACL中创建条目，使后续MAC检查能找到
                        _mongoManager.CreateResource(fileId, fileName, 0, owner);
                        _mongoManager.SetResourceSecurityLabel(fileId, ownerLabel, owner);
                        System.Diagnostics.Debug.WriteLine($"[BLP创建] 文件 {fileId} ACL已创建，密级={ownerLabel}");
                    }
                    return success ? $"SUCCESS|{fileId}\n\n" : "ERROR|Failed\n\n";
                }

                // 读取文件
                if (op == "FILE_READ")
                {
                    if (p.Length < 3 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string fileId = p[1];
                    string username = p[2];

                    string authReason;
                    var authDecision = EvaluateAuthorization(username, fileId, op, null, out authReason, fileId, isRead: true);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return $"ERROR|{authReason}\n\n";

                    string content = _fileManager.ReadFile(fileId, username);
                    return content != null ? $"SUCCESS|{content}\n\n" : "ERROR|PermissionDenied\n\n";
                }

                // 编辑文件
                if (op == "FILE_EDIT")
                {
                    if (p.Length < 4 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string fileId = p[1];
                    string username = p[2];
                    string newContent = p[3];

                    string authReason;
                    var authDecision = EvaluateAuthorization(username, fileId, op, null, out authReason, fileId, isRead: false);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return $"ERROR|{authReason}\n\n";

                    bool success = _fileManager.EditFile(fileId, newContent, username);
                    return success ? "SUCCESS|OK\n\n" : "ERROR|PermissionDenied\n\n";
                }

                // 删除文件
                if (op == "FILE_DELETE")
                {
                    if (p.Length < 3 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string fileId = p[1];
                    string username = p[2];

                    string authReason;
                    var authDecision = EvaluateAuthorization(username, fileId, op, null, out authReason, fileId, isRead: false);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return $"ERROR|{authReason}\n\n";

                    bool success = _fileManager.DeleteFile(fileId, username);
                    return success ? "SUCCESS|OK\n\n" : "ERROR|PermissionDenied\n\n";
                }

                // 获取文件列表
                if (op == "FILE_LIST")
                {
                    if (p.Length < 2 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string username = p[1];
                    var allFiles = _fileManager.GetUserFiles(username);

                    // MAC过滤：隐藏用户密级不足以读取的文件
                    var visibleFiles = new List<FileMetadata>();
                    foreach (var file in allFiles)
                    {
                        string dummy;
                        if (PerformMACCheck(username, file.FileId, isRead: true, out dummy))
                            visibleFiles.Add(file);
                        else
                            System.Diagnostics.Debug.WriteLine($"[MAC列表过滤] 隐藏文件 {file.FileName} (ID:{file.FileId})：{dummy}");
                    }

                    var result = new System.Text.StringBuilder();
                    result.Append($"SUCCESS|{visibleFiles.Count}");

                    foreach (var file in visibleFiles)
                    {
                        int perms = _fileManager.GetUserPermissions(file.FileId, username);
                        result.Append($"|{file.FileId}|{file.FileName}|{file.Owner}|{file.FileSize}|{file.CreatedTime:yyyy-MM-dd HH:mm}|{perms}");
                    }

                    result.Append("\n\n");
                    return result.ToString();
                }

                // 获取文件信息
                if (op == "FILE_INFO")
                {
                    if (p.Length < 3 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string fileId = p[1];
                    string username = p[2];

                    string authReason;
                    var authDecision = EvaluateAuthorization(username, fileId, op, null, out authReason, fileId, isRead: true);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return $"ERROR|{authReason}\n\n";

                    var file = _fileManager.GetFileInfo(fileId);
                    if (file != null)
                    {
                        int perms = _fileManager.GetUserPermissions(fileId, username);
                        return $"SUCCESS|{file.FileName}|{file.Owner}|{file.FileSize}|{file.CreatedTime:yyyy-MM-dd HH:mm}|{perms}\n\n";
                    }
                    return "ERROR|NotFound\n\n";
                }

                // ========== DAC权限管理命令 ==========
                // DAC：资源所有者主导授权/撤销，支持 ACL 与 capability

                // 检查权限（新版：使用 FileManager）
                if (op == "DAC_CHECK_PERMISSION")
                {
                    if (p.Length < 4 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string fileId = p[1];
                    string username = p[2];
                    int permissionValue = int.Parse(p[3]);

                    // 读权限为纯Read(1)；含Write/Delete/Admin时按写操作进行MAC检查
                    bool isReadOp = (permissionValue & ~(int)AccessControlType.Read & ~(int)AccessControlType.Execute) == 0;

                    string authReason;
                    var authDecision = EvaluateAuthorization(username, fileId, op, permissionValue, out authReason, fileId, isReadOp);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return $"ERROR|{authReason}\n\n";

                    // capability仅作为快速通道，不存在时回退到FileManager ACL
                    if (HasEffectiveCapability(fileId, username, (CapabilityAction)permissionValue, out _))
                        return "SUCCESS|TRUE\n\n";

                    // 通过 FileManager 获取权限
                    int userPerms = _fileManager.GetUserPermissions(fileId, username);
                    bool hasPermission = (userPerms & permissionValue) != 0;

                    return hasPermission ? "SUCCESS|TRUE\n\n" : "SUCCESS|FALSE\n\n";
                }

                // 获取资源信息
                if (op == "DAC_GET_RESOURCE")
                {
                    if (p.Length < 3 || _mongoManager == null || _dbManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string resourceId = p[1];
                    string requestUser = p[2];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, resourceId, op, null, out authReason, resourceId, isRead: true);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return $"ERROR|{authReason}\n\n";

                    var acl = _mongoManager.GetResourceACL(resourceId);

                    if (acl != null)
                    {
                        // 返回格式: SUCCESS|resourceName|owner|resourceType|isPublic|securityLabel
                        return $"SUCCESS|{acl.ResourceName}|{acl.Owner}|{acl.ResourceType}|{acl.IsPublic}|{(int)acl.SecurityLabel}\n\n";
                    }

                    // 回退到FileManager文件
                    var file = _fileManager?.GetFileInfo(resourceId);
                    if (file != null)
                    {
                        string owner = _fileManager.GetFileOwner(resourceId) ?? "unknown";
                        var ownerUser = _mongoManager?.GetUser(owner);
                        int label = (int)(ownerUser?.SecurityLabel ?? SecurityLabel.Internal);
                        return $"SUCCESS|{file.FileName}|{owner}|File|false|{label}\n\n";
                    }
                    return "ERROR|NotFound\n\n";
                }

                // 授予权限（新版：使用 FileManager）
                if (op == "DAC_GRANT_PERMISSION")
                {
                    if (p.Length < 5 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string fileId = p[1];
                    string targetUser = p[2];
                    int permissionValue = int.Parse(p[3]);
                    string requestUser = p[4];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, fileId, op, permissionValue, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    // BLP: 被授权方必须有足够的密级访问该资源
                    if (_securityPolicy.Access.Mode != AccessControlMode.DAC && _mongoManager != null)
                    {
                        bool isReadGrant = (permissionValue & (int)AccessControlType.Read) != 0
                                        || permissionValue == (int)AccessControlType.Execute;
                        string macReason;
                        if (!PerformMACCheck(targetUser, fileId, isReadGrant, out macReason))
                        {
                            System.Diagnostics.Debug.WriteLine($"[BLP授权拒绝] {requestUser}→{targetUser}: {macReason}");
                            return $"ERROR|MAC拒绝授权: {macReason}\n\n";
                        }
                    }

                    bool success = _fileManager.ShareFile(fileId, targetUser,
                        (AccessControlType)permissionValue, requestUser);
                    if (!success) return "ERROR|PermissionDenied\n\n";

                    AddCapabilityToken(fileId, targetUser, (CapabilityAction)permissionValue, 7);

                    return "SUCCESS|OK\n\n";
                }

                if (op == "DAC_GRANT_CAPABILITY")
                {
                    if (p.Length < 6 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string resourceId = p[1];
                    string targetUser = p[2];
                    int actionValue = int.Parse(p[3]);
                    string requestUser = p[4];
                    int ttlDays = int.Parse(p[5]);

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, resourceId, op, actionValue, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    // BLP: 被授权方必须有足够的密级访问该资源
                    if (_securityPolicy.Access.Mode != AccessControlMode.DAC && _mongoManager != null)
                    {
                        bool isReadGrant = (actionValue & (int)AccessControlType.Read) != 0
                                        || actionValue == (int)AccessControlType.Execute;
                        string macReason;
                        if (!PerformMACCheck(targetUser, resourceId, isReadGrant, out macReason))
                        {
                            System.Diagnostics.Debug.WriteLine($"[BLP授权拒绝] {requestUser}→{targetUser}: {macReason}");
                            return $"ERROR|MAC拒绝授权: {macReason}\n\n";
                        }
                    }

                    bool success = _fileManager.ShareFile(resourceId, targetUser,
                        (AccessControlType)actionValue, requestUser);
                    if (!success) return "ERROR|PermissionDenied\n\n";

                    AddCapabilityToken(resourceId, targetUser, (CapabilityAction)actionValue, ttlDays);

                    return "SUCCESS|OK\n\n";
                }

                if (op == "DAC_REVOKE_CAPABILITY")
                {
                    if (p.Length < 5 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string resourceId = p[1];
                    string targetUser = p[2];
                    int actionValue = int.Parse(p[3]);
                    string requestUser = p[4];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, targetUser, op, actionValue, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    bool success = _fileManager.UnshareFile(resourceId, targetUser,
                        (AccessControlType)actionValue, requestUser);
                    if (!success) return "ERROR|PermissionDenied\n\n";

                    RemoveCapabilityToken(resourceId, targetUser, (CapabilityAction)actionValue);

                    return "SUCCESS|OK\n\n";
                }

                // 撤销权限（新版：使用 FileManager）
                if (op == "DAC_REVOKE_PERMISSION")
                {
                    if (p.Length < 5 || _fileManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string fileId = p[1];
                    string targetUser = p[2];
                    int permissionValue = int.Parse(p[3]);
                    string requestUser = p[4];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, targetUser, op, permissionValue, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    bool success = _fileManager.UnshareFile(fileId, targetUser, 
                        (AccessControlType)permissionValue, requestUser);
                    return success ? "SUCCESS|OK\n\n" : "ERROR|PermissionDenied\n\n";
                }

                // 转移所有权
                if (op == "DAC_TRANSFER_OWNERSHIP")
                {
                    if (p.Length < 4 || _mongoManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string resourceId = p[1];
                    string newOwner = p[2];
                    string requestUser = p[3];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, resourceId, op, null, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    bool success = _mongoManager.TransferOwnership(resourceId, newOwner, requestUser);
                    return success ? "SUCCESS|OK\n\n" : "ERROR|PermissionDenied\n\n";
                }

                // ========== MAC强制访问控制命令 ==========
                // MAC：系统强制约束，用户不能自行修改标签/角色

                // 设置资源安全标签
                if (op == "DAC_SET_SECURITY_LABEL")
                {
                    if (p.Length < 4 || _mongoManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string resourceId = p[1];
                    int labelValue = int.Parse(p[2]);
                    string requestUser = p[3];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, resourceId, op, labelValue, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    // BLP 宁静性：记录旧密级，防止非授权降密
                    int oldLabelVal = (int)(_mongoManager.GetResourceACL(resourceId)?.SecurityLabel ?? 0);
                    if (labelValue < oldLabelVal)
                    {
                        // 降密操作需要系统管理员
                        var reqUser = _dbManager?.GetUserChallenge(requestUser);
                        if (reqUser == null || reqUser.UserType != UserType.SYSTEM_ADMIN)
                        {
                            System.Diagnostics.Debug.WriteLine($"[BLP宁静性] 拒绝降密: {resourceId} {oldLabelVal}→{labelValue}, 操作者={requestUser}");
                            _dbManager?.LogAuditEvent(AuditLogType.ACCESS_DENIED, requestUser,
                                $"BLP宁静性拒绝降密: {resourceId} {(SecurityLabel)oldLabelVal}→{(SecurityLabel)labelValue}", "",
                                severity: 2, resourceId: resourceId, action: "SET_SECURITY_LABEL", accessGranted: false);
                            return "ERROR|BLP拒绝降密\n\n";
                        }
                    }

                    bool success = _mongoManager.SetResourceSecurityLabel(resourceId,
                        (SecurityLabel)labelValue, requestUser);
                    if (success)
                    {
                        _dbManager?.LogAuditEvent(AuditLogType.SYSTEM_ERROR, requestUser,
                            $"密级变更: {resourceId} {(SecurityLabel)oldLabelVal}→{(SecurityLabel)labelValue}", "",
                            severity: 1, resourceId: resourceId, action: "SET_SECURITY_LABEL", accessGranted: true);
                    }
                    return success ? "SUCCESS|OK\n\n" : "ERROR|Failed\n\n";
                }

                // 设置用户安全标签（仅安全管理员）
                if (op == "DAC_SET_USER_LABEL")
                {
                    if (p.Length < 4 || _mongoManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string targetUser = p[1];
                    int labelValue = int.Parse(p[2]);
                    string requestUser = p[3];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, targetUser, op, labelValue, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    bool success = _mongoManager.SetUserSecurityLabel(targetUser,
                        (SecurityLabel)labelValue, requestUser);
                    return success ? "SUCCESS|OK\n\n" : "ERROR|Failed\n\n";
                }

                // 设置用户角色（仅系统管理员）
                if (op == "DAC_SET_USER_ROLE")
                {
                    if (p.Length < 4 || _mongoManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string targetUser = p[1];
                    int roleValue = int.Parse(p[2]);
                    string requestUser = p[3];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, targetUser, op, roleValue, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    // 写MongoDB
                    bool mongoOk = _mongoManager.SetUserRole(targetUser, (UserRole)roleValue);

                    // 同步写SQL Server UserType
                    UserType sqlType = roleValue switch
                    {
                        1 => UserType.SECURITY_ADMIN,
                        2 => UserType.AUDIT_ADMIN,
                        3 => UserType.SYSTEM_ADMIN,
                        _ => UserType.NORMAL_USER
                    };
                    var user = _dbManager?.GetUser(targetUser);
                    if (user != null)
                    {
                        user.UserType = sqlType;
                        _dbManager?.UpdateUser(user);
                    }

                    return mongoOk ? "SUCCESS|OK\n\n" : "ERROR|Failed\n\n";
                }

                // 获取当前访问控制模式
                if (op == "GET_ACCESS_MODE")
                {
                    string mode = _securityPolicy.Access.Mode == AccessControlMode.DAC ? "DAC"
                        : _securityPolicy.Access.Mode == AccessControlMode.MAC ? "MAC"
                        : "HYBRID";
                    return $"SUCCESS|{mode}\n\n";
                }

                // 获取用户角色信息
                if (op == "DAC_GET_USER_INFO")
                {
                    if (p.Length < 2 || _dbManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string username = p[1];
                    string requestUser = p.Length >= 3 ? p[2] : string.Empty;

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, username, op, null, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    // 优先从MongoDB读取角色和密级
                    int role = 0;
                    int label = 1;
                    bool isAdmin = false;

                    var mongoUser = _mongoManager?.GetUser(username);
                    if (mongoUser != null)
                    {
                        role = (int)mongoUser.UserRole;
                        label = (int)mongoUser.SecurityLabel;
                        isAdmin = mongoUser.UserRole == UserRole.SystemAdministrator
                               || mongoUser.UserRole == UserRole.SecurityAdministrator;
                    }
                    else
                    {
                        // 回退到SQL Server
                        var fallbackUser = _dbManager.GetUserChallenge(username);
                        if (fallbackUser != null)
                        {
                            role = (int)fallbackUser.UserType;
                            isAdmin = fallbackUser.UserType == UserType.SECURITY_ADMIN
                                   || fallbackUser.UserType == UserType.SYSTEM_ADMIN;
                        }
                        else
                        {
                            return "ERROR|NotFound\n\n";
                        }
                    }

                    return $"SUCCESS|{role}|{label}|{(isAdmin ? "true" : "false")}\n\n";
                }

                // ========== 用户管理命令（安全管理员） ==========

                if (op == "ADMIN_UNLOCK_USER")
                {
                    if (p.Length < 3 || _dbManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string targetUser = p[1];
                    string requestUser = p[2];

                    string authReason;
                    var authDecision = EvaluateAuthorization(requestUser, targetUser, op, null, out authReason);
                    if (authDecision != AuthorizationDecision.ALLOW)
                        return "ERROR|PermissionDenied\n\n";

                    var userInfo = _dbManager.GetUserChallenge(targetUser);
                    if (userInfo == null)
                        return "ERROR|NotFound\n\n";

                    bool success = _dbManager.UnlockUser(targetUser);
                    return success ? "SUCCESS|OK\n\n" : "ERROR|Failed\n\n";
                }

                // 获取所有用户列表（MongoDB优先）
                if (op == "GET_ALL_USERS")
                {
                    if (_dbManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string requestUser = p.Length >= 2 ? p[1] : string.Empty;
                    if (!string.IsNullOrEmpty(requestUser))
                    {
                        string authReason;
                        var authDecision = EvaluateAuthorization(requestUser, string.Empty, op, null, out authReason);
                        if (authDecision != AuthorizationDecision.ALLOW)
                            return "ERROR|PermissionDenied\n\n";
                    }

                    var users = _dbManager.GetAllUsers();
                    var result = new System.Text.StringBuilder();
                    result.Append($"SUCCESS|{users.Count}");

                    foreach (var user in users)
                    {
                        // 格式：Username|Email|Phone|UserType|ApprovalStatus|FailedLoginAttempts
                        result.Append($"|{user.Username}|{user.Email}|{user.Phone}|{(int)user.UserType}|{(int)user.ApprovalStatus}|{user.FailedLoginAttempts}");
                    }

                    result.Append("\n\n");
                    System.Diagnostics.Debug.WriteLine($"[GET_ALL_USERS] 返回 {users.Count} 个用户");
                    return result.ToString();
                }

                // 获取待审核用户列表（MongoDB优先）
                if (op == "GET_PENDING_USERS")
                {
                    if (_dbManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string requestUser = p.Length >= 2 ? p[1] : string.Empty;
                    if (!string.IsNullOrEmpty(requestUser))
                    {
                        string authReason;
                        var authDecision = EvaluateAuthorization(requestUser, string.Empty, op, null, out authReason);
                        if (authDecision != AuthorizationDecision.ALLOW)
                            return "ERROR|PermissionDenied\n\n";
                    }

                    var users = _dbManager.GetPendingApprovalUsers();
                    var result = new System.Text.StringBuilder();
                    result.Append($"SUCCESS|{users.Count}");

                    foreach (var user in users)
                    {
                        // 格式：Username|Email|Phone|UserType|ApprovalStatus|FailedLoginAttempts
                        result.Append($"|{user.Username}|{user.Email}|{user.Phone}|{(int)user.UserType}|{(int)user.ApprovalStatus}|{user.FailedLoginAttempts}");
                    }

                    result.Append("\n\n");
                    System.Diagnostics.Debug.WriteLine($"[GET_PENDING_USERS] 返回 {users.Count} 个待审核用户");
                    return result.ToString();
                }

                // ========== 文件权限管理命令（系统管理员） ==========

                // 获取所有权限列表
                if (op == "FILE_PERM_LIST_ALL")
                {
                    if (_userFilePermissionsManager == null || _dbManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string requestUser = p.Length >= 2 ? p[1] : string.Empty;
                    if (!string.IsNullOrEmpty(requestUser))
                    {
                        string authReason;
                        var authDecision = EvaluateAuthorization(requestUser, string.Empty, op, null, out authReason);
                        if (authDecision != AuthorizationDecision.ALLOW)
                            return "ERROR|PermissionDenied\n\n";
                    }

                    var allPerms = _userFilePermissionsManager.GetAllPermissionsFlat();
                    var result = new System.Text.StringBuilder();
                    result.Append($"SUCCESS|{allPerms.Count}");

                    foreach (var perm in allPerms)
                    {
                        result.Append($"|{perm.Username}|{perm.FileName}|{perm.Permission}");
                    }

                    result.Append("\n\n");
                    return result.ToString();
                }

                // 添加权限
                if (op == "FILE_PERM_ADD")
                {
                    if (p.Length < 4 || _userFilePermissionsManager == null || _dbManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string username = p[1];
                    string fileName = p[2];
                    string permission = p[3];
                    string requestUser = p.Length >= 5 ? p[4] : string.Empty;

                    if (!string.IsNullOrEmpty(requestUser))
                    {
                        string authReason;
                        var authDecision = EvaluateAuthorization(requestUser, username, op, null, out authReason);
                        if (authDecision != AuthorizationDecision.ALLOW)
                            return "ERROR|PermissionDenied\n\n";
                    }

                    bool success = _userFilePermissionsManager.AddUserFilePermission(username, fileName, permission);
                    return success ? "SUCCESS|OK\n\n" : "ERROR|Failed\n\n";
                }

                // 删除权限
                if (op == "FILE_PERM_REMOVE")
                {
                    if (p.Length < 3 || _userFilePermissionsManager == null || _dbManager == null)
                        return "ERROR|InvalidFormat\n\n";

                    string username = p[1];
                    string fileName = p[2];
                    string requestUser = p.Length >= 4 ? p[3] : string.Empty;

                    if (!string.IsNullOrEmpty(requestUser))
                    {
                        string authReason;
                        var authDecision = EvaluateAuthorization(requestUser, username, op, null, out authReason);
                        if (authDecision != AuthorizationDecision.ALLOW)
                            return "ERROR|PermissionDenied\n\n";
                    }

                    bool success = _userFilePermissionsManager.RemoveUserFilePermission(username, fileName);
                    return success ? "SUCCESS|OK\n\n" : "ERROR|Failed\n\n";
                }

                return "ERROR|Unknown\n\n";
            }
            catch (Exception ex)
            {
                return $"ERROR|{ex.Message}\n\n";
            }
        }

        public void Stop()
        {
            _isRunning = false;
            _cancellationTokenSource?.Cancel();
            _listener?.Stop();
        }
    }
}