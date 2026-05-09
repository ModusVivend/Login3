#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <windows.h>
#include <wincrypt.h>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <map>
#import "C:\Program Files\Common Files\System\ado\msado15.dll" \
    no_namespace rename("EOF", "EndOfFile")
#include "Log.h"
#include "NetworkManager.h"
#include "SmtpManager.h"
#include "OTPProvider.h"
#include "OTPSessionManager.h"
class LogManager;

// 用户类型枚举
enum class UserType {
    NORMAL_USER = 0,        // 普通用户
    SECURITY_ADMIN = 1,    // 安全管理员
    AUDIT_ADMIN = 2,        // 审计管理员
    SYSTEM_ADMIN = 3        // 系统管理员
};

// 用户审核状态枚举
enum class UserApprovalStatus {
    PENDING,            // 待审核
    APPROVED,           // 已审核通过
    REJECTED            // 已拒绝
};

// 密保问题结构体
struct SecurityQuestion {
    int id;
    std::string username;
    std::string question;
    std::string answer;
    int questionOrder;  // 问题顺序：1, 2, 3

    SecurityQuestion() : id(0), questionOrder(0) {}
    SecurityQuestion(const std::string& user, const std::string& q,
        const std::string& a, int order)
        : username(user), question(q), answer(a), questionOrder(order) {
    }
};

// 账户锁定策略常量
#define MAX_FAILED_ATTEMPTS 3    // 最大失败尝试次数
#define LOCKOUT_DURATION 180     // 锁定时长（秒）

// 用户信息结构体
struct UserInfo {
    std::string username;
    std::string password;  // 现在存储的是密码的哈希值
    std::string email;
    std::string phone;  // 添加手机号字段
    UserType userType;  // 用户类型
    int failedLoginAttempts;  // 登录失败次数
    std::string lockoutStartTime;  // 锁定开始时间（YYYY-MM-DD HH:MM:SS格式）
    std::string lockoutEndTime;    // 锁定结束时间（YYYY-MM-DD HH:MM:SS格式）
    UserApprovalStatus approvalStatus;  // 用户审核状态
    
    // 哈希类型标志
    bool useMultipleHash;  // 是否使用多重哈希
    
    // OTP验证状态
    bool emailOTPVerified;  // 邮箱OTP验证状态
    bool phoneOTPVerified;  // 手机号OTP验证状态
    int challengeN;  // 挑战值n
    std::string challengeR;  // 随机值r
    std::string nextHashToSend = "";

    // 默认构造函数
    UserInfo() : userType(UserType::NORMAL_USER), failedLoginAttempts(0), lockoutStartTime(""), lockoutEndTime(""), approvalStatus(UserApprovalStatus::APPROVED), useMultipleHash(false), emailOTPVerified(false), phoneOTPVerified(false), challengeN(0), challengeR("") {}

    // 带参数的构造函数
    UserInfo(const std::string& name, const std::string& pwd, const std::string& mail,
        const std::string& ph = "", UserType type = UserType::NORMAL_USER, UserApprovalStatus status = UserApprovalStatus::APPROVED)
        : username(name), password(pwd), email(mail), phone(ph), userType(type), failedLoginAttempts(0), lockoutStartTime(""), lockoutEndTime(""), approvalStatus(status), useMultipleHash(false), emailOTPVerified(false), phoneOTPVerified(false), challengeN(0), challengeR("") {}
    };

class UserManager {
private:
    std::vector<UserInfo> users;
    std::string dataFileName;
    LogManager* logManager;  // 日志管理器指针

    // 数据库连接相关
    _ConnectionPtr m_pConnection;
    bool m_bConnected;

    // 网络管理器
 
    bool m_useNetwork;  // 是否使用网络模式

    // SMTP管理器，用于发送验证码
    SmtpManager m_smtpManager;

    // OTP管理器
    OTPSessionManager* m_otpManager;

    // 密保问题文件存储
    std::string m_securityQuestionsFileName; // 密保问题文件名

    // 初始化数据库连接
    bool InitializeDatabaseConnection();

    // 添加密码加密相关的方法
    bool VerifyPassword(const std::string& password, const std::string& hash);

    // 文件存储方法
    bool SaveUsersToFile();
    bool LoadUsersFromFile();

    // 密保问题文件存储方法
    bool DeleteSecurityQuestionsFromFile(const std::string& username);

    // 检查用户名是否可用并生成挑战值
    std::pair<bool, std::pair<int, std::string>> CheckUsernameAndGenerateChallenges(const std::string& username);
    
    // 使用已哈希的密码进行注册
    bool RegisterUserWithHashedPassword(const std::string& username, const std::string& plainPassword,
        const std::string& email, const std::string& phone, UserType userType);

public: 
    bool ProcessNetworkGetLoginChallenges(const std::string& username, int& challengeN, std::string& challengeR);
    // 网络请求处理方法
    bool UserManager::ProcessNetworkGetChallenges(const std::string& username,
        const std::string& email,
        const std::string& phone,   // 移除password参数
        int& challengeN,
        std::string& challengeR);
    
    NetworkManager m_networkManager;
    std::string HashNTimes(const std::string& input, int times);
    bool UserManager::ProcessNetworkRegisterFinal(const std::string& username,
        const std::string& hash1000Times);

    // 🔐 标志：指示用户是否需要强制修改密码（N耗尽）
    bool m_mustChangePassword = false;
    std::string m_mustChangePasswordUser = "";
    std::string m_lastNetworkLoginFailureCode = "";


    bool ProcessNetworkLogin(const std::string& username, const std::string& hashedPassword, const std::string& challengeR, UserType& userType);
    bool ProcessNetworkLogin(const std::string& username, const std::string& password, UserType& userType); // 兼容旧版本
    // 获取挑战值的网络处理函数
    bool ProcessNetworkGetChallenges(const std::string& username,
        const std::string& email,
        const std::string& password,   // ← 加这里！
        const std::string& phone,
        int& challengeN,
        std::string& challengeR);
    bool ProcessNetworkRegister(const std::string& username, const std::string& hashedPassword,
        const std::string& email, const std::string& phone, UserType userType, int challengeN, const std::string& challengeR);
    // 兼容旧版本的注册函数 - 已移除重复声明
    bool ProcessNetworkForgotPassword(const std::string& username, const std::string& email,
        const std::string& newPassword);
    bool ProcessNetworkForgotByPhone(const std::string& username, const std::string& phone,
        const std::string& newPassword);

    bool IsUserLocked(const std::string& username);
    bool UnlockUser(const std::string& username); // 管理员手动解锁用户
    static bool CheckPasswordComplexity(const std::string& password);
    static std::string GetPasswordComplexityRules();
    std::string FindUsernameByEmail(const std::string& email);
    std::string FindUsernameByPhone(const std::string& phone);
    bool IsEmailExists(const std::string& email);
    bool IsPhoneExists(const std::string& phone);


    std::string HashSecurityAnswer(const std::string& answer, const std::string& username);

    // 修改现有的文件存储和加载方法签名
    bool SaveSecurityQuestionsToFile(const std::string& username,
        const std::vector<std::pair<std::string, std::string>>& questions);
    std::vector<SecurityQuestion> LoadSecurityQuestionsFromFile(const std::string& username);
    bool SaveLogToDatabase(LogType type, const std::string& username, const std::string& details, const std::string& ipAddress);
    std::string HashPassword(const std::string& password);
    
    // 多次哈希加密函数
    std::string HashPasswordMultiple(const std::string& password, const std::string& salt, int iterations);
    bool VerifyPasswordMultiple(const std::string& password, const std::string& salt, int iterations, const std::string& hash);
    
    // 生成随机挑战值函数
    std::string GenerateRandomChallengeR(int length = 16);
    int GenerateDefaultChallengeN();
    
    // 重置用户的挑战值
    void ResetUserChallenges(UserInfo& user);



    
    // 更新用户的挑战值
    bool UpdateUserChallenge(const std::string& username, int newN, const std::string& newR);
    UserManager();  // 默认构造函数
    UserManager(const std::string& filename);  // 带参数的构造函数

    // 设置日志管理器
    void SetLogManager(LogManager* logManager);
    
    // 获取SMTP管理器
    SmtpManager& GetSmtpManager() { return m_smtpManager; }
    
    // 设置SMTP服务器信息
    void SetSmtpServer(const std::string& server, int port, const std::string& username, const std::string& password, bool useSSL = false) {
        m_smtpManager.SetSmtpServer(server, port, username, password, useSSL);
    }

    // 设置OTP管理器
    void SetOTPSessionManager(OTPSessionManager* otpManager) { m_otpManager = otpManager; }
    
    // 获取OTP管理器
    OTPSessionManager* GetOTPSessionManager() { return m_otpManager; }

    // 网络设置
    void SetNetworkMode(bool useNetwork) { m_useNetwork = useNetwork; }
    bool IsNetworkMode() const { return m_useNetwork; }
    void SetServerAddress(const std::string& ip, int port) {
        m_networkManager.SetServerAddress(ip, port);
    }
    bool TestServerConnection() { return m_networkManager.TestConnection(); }

    // 数据库操作方法
    bool ConnectToDatabase();
    void DisconnectFromDatabase();
    bool IsDatabaseConnected() const { return m_bConnected; }

    // 注册新用户
    bool RegisterUser(const std::string& username, const std::string& password, const std::string& email, const std::string& phone = "", UserType userType = UserType::NORMAL_USER);
    bool RegisterUserWithChallenges(const std::string& username, const std::string& password, const std::string& email, const std::string& phone, UserType userType);

    // OTP验证相关方法
    std::string SendOTPForRegistration(const std::string& target, OTPSendMethod method, std::string& errorMsg);
    bool VerifyOTPForRegistration(const std::string& sessionId, const std::string& otpCode, std::string& errorMsg);
    bool IsEmailOTPVerified(const std::string& email) const;
    bool IsPhoneOTPVerified(const std::string& phone) const;

    // 登录时OTP验证相关方法
    std::string SendOTPForLogin(const std::string& username, OTPSendMethod method, std::string& errorMsg);
    bool VerifyOTPForLogin(const std::string& sessionId, const std::string& otpCode, std::string& errorMsg);
    bool IsUserOTPRequired(const std::string& username) const;
    bool CheckUserOTPVerificationStatus(const std::string& username) const;
    bool IsEmailOTPRequired(const std::string& username) const;
    bool IsPhoneOTPRequired(const std::string& username) const;

    // 密码重置时OTP验证相关方法
    bool SendOTPForForgotPassword(const std::string& username, const std::string& identifier, const std::string& otpType);
    bool VerifyOTPForForgotPassword(const std::string& username, const std::string& otp, const std::string& identifier, const std::string& otpType);
    bool IsForgotPasswordOTPRequired(const std::string& username);
    bool IsForgotPasswordEmailOTPRequired(const std::string& username);
    bool IsForgotPasswordPhoneOTPRequired(const std::string& username);

    // 用户登录验证
    // 获取用户的挑战值
    bool GetUserChallenges(const std::string& username, int& challengeN, std::string& challengeR);
    
    // 使用多次哈希的密码进行登录
    bool LoginUserWithMultipleHash(const std::string& username, const std::string& nthHashPassword, UserType& userType);
    
    // 兼容旧版本的登录函数
    bool LoginUser(const std::string& username, const std::string& password, UserType& userType);
    
    // 验证当前密码（仅用于修改密码时的验证，不修改用户状态）
    bool VerifyCurrentPassword(const std::string& username, const std::string& password);

    // 找回密码
    bool ForgotPassword(const std::string& username, const std::string& email, const std::string& newPassword);

    // 通过手机号找回密码
    bool ForgotPasswordByPhone(const std::string& username, const std::string& phone, const std::string& newPassword);

    // 验证手机号并允许用户设置新密码
    bool VerifyPhoneAndAllowPasswordReset(const std::string& username, const std::string& phone);
    bool UpdateUserPassword(const std::string& username, const std::string& newPassword);

    // 检查用户名是否存在
    bool IsUsernameExists(const std::string& username);

    // 检查邮箱是否与用户名匹配
    bool IsEmailMatch(const std::string& username, const std::string& email);

    // 检查手机号是否与用户名匹配
    bool IsPhoneMatch(const std::string& username, const std::string& phone);

    // 保存用户数据到数据库
    bool SaveUsersToDatabase();

    // 从数据库加载用户数据
    bool LoadUsersFromDatabase();

    // 添加从数据库加载日志的方法
    std::vector<LogEntry> LoadLogsFromDatabase();
    // 带时间范围过滤的日志加载方法
    std::vector<LogEntry> LoadLogsFromDatabase(const std::string& startTime, const std::string& endTime);

    // 生成随机密码
    std::string GenerateRandomPassword(int length = 8);

    // 获取用户类型字符串表示
    std::string GetUserTypeString(UserType type);

    // 根据字符串获取用户类型
    UserType GetUserTypeFromString(const std::string& typeStr);

    // 获取用户审核状态字符串表示
    std::string GetUserApprovalStatusString(UserApprovalStatus status);

    // 根据字符串获取用户审核状态
    UserApprovalStatus GetUserApprovalStatusFromString(const std::string& statusStr);

    // 添加缺失的方法声明
    const std::vector<UserInfo>& GetUsers() const;
    int FindUser(const std::string& username) const;
    bool AddUser(const UserInfo& user);
    bool UpdateUser(const std::string& oldUsername, const UserInfo& updatedUser);
    bool UpdateUserInfo(const std::string& username, std::function<void(UserInfo&)> updateFunc);
    bool DeleteUser(const std::string& username);

    // 新增：通过网络命令获取用户列表（MongoDB优先）
    bool LoadUsersFromNetwork(const std::string& requestUser);
    bool LoadPendingUsersFromNetwork(const std::string& requestUser);

    // 审核用户相关方法
    bool ApproveUser(const std::string& username);
    bool RejectUser(const std::string& username);
    std::vector<UserInfo> GetPendingUsers() const;

    // 🔐 密保问题相关方法（使用文件存储）
    bool SetSecurityQuestions(const std::string& username,
        const std::vector<std::pair<std::string, std::string>>& questions);
    bool VerifySecurityQuestions(const std::string& username,
        const std::vector<std::string>& answers);
    std::vector<SecurityQuestion> GetSecurityQuestions(const std::string& username);
    bool HasSecurityQuestions(const std::string& username);
    bool ResetPasswordBySecurityQuestions(const std::string& username,
        const std::vector<std::string>& answers,
        const std::string& newPassword);
    bool DeleteSecurityQuestions(const std::string& username);
    bool AdminUnlockUser(const std::string& username, const std::string& requestUser);

    // 🔐 检查是否需要强制修改密码（N耗尽）
    bool MustChangePassword() const { return m_mustChangePassword; }
    std::string GetMustChangePasswordUser() const { return m_mustChangePasswordUser; }
    std::string GetLastNetworkLoginFailureCode() const { return m_lastNetworkLoginFailureCode; }
    void ClearMustChangePasswordFlag() { m_mustChangePassword = false; m_mustChangePasswordUser = ""; }
    void ClearLastNetworkLoginFailureCode() { m_lastNetworkLoginFailureCode.clear(); }
};