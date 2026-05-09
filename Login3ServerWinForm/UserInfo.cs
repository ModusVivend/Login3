using System;

namespace Login3ServerWinForm
{
    /// <summary>
    /// 用户类型枚举 - 与Login3完全一致
    /// </summary>
    public enum UserType
    {
        NORMAL_USER = 0,
        SECURITY_ADMIN = 1,
        AUDIT_ADMIN = 2,
        SYSTEM_ADMIN = 3  // 新增：系统管理员
    }

    /// <summary>
    /// 用户状态枚举 - 与Login3完全一致
    /// </summary>
    public enum UserStatus
    {
        ACTIVE = 0,
        LOCKED = 1,
        PENDING_APPROVAL = 2
    }

    /// <summary>
    /// 审核状态枚举 - 与Login3完全一致
    /// </summary>
    public enum UserApprovalStatus
    {
        PENDING = 0,
        APPROVED = 1,
        REJECTED = 2
    }

    /// <summary>
    /// 审计日志类型 - 与Login3完全一致
    /// </summary>
    public enum AuditLogType
    {
        USER_REGISTERED = 1,
        USER_LOGIN_SUCCESS = 2,
        USER_LOGIN_FAILED = 3,
        USER_LOGOUT = 4,
        USER_LOCKED = 5,
        USER_APPROVED = 6,
        USER_REJECTED = 7,
        SYSTEM_ERROR = 8,
        FORGOT_PASSWORD_CHECK = 9,
        FORGOT_PASSWORD_SUCCESS = 10,
        FORGOT_PASSWORD_FAILED = 11,
        PASSWORD_RESET_SUCCESS = 12,
        PASSWORD_RESET_FAILED = 13,
        ACCESS_DENIED = 14
    }

    /// <summary>
    /// 用户信息结构体 - 与Login3完全相同
    /// </summary>
    public class UserInfo
    {
        public string Username { get; set; } = string.Empty;
        public string Password { get; set; } = string.Empty;                    // 存储 H^{N+1}(pwd + r)
        public string Email { get; set; } = string.Empty;
        public string Phone { get; set; } = string.Empty;
        public UserType UserType { get; set; } = UserType.NORMAL_USER;
        public int FailedLoginAttempts { get; set; }
        public UserApprovalStatus ApprovalStatus { get; set; } = UserApprovalStatus.PENDING;
        public bool IsLocked { get; set; }
        public DateTime? LastLoginTime { get; set; }
        public DateTime? PasswordChangedTime { get; set; }
        public DateTime? LastActivityTime { get; set; }

        // 完全对应你的数据库字段
        public int PasswordChallengeN { get; set; } = 1000;        // 当前剩余迭代次数
        public string PasswordChallengeR { get; set; } = string.Empty;  // 32位随机挑战值

        public UserInfo() { }

        public UserInfo(string username, string password, string email, string phone, UserType userType = UserType.NORMAL_USER)
        {
            Username = username;
            Password = password;
            Email = email;
            Phone = phone;
            UserType = userType;
            ApprovalStatus = UserApprovalStatus.PENDING;
        }
    }
}