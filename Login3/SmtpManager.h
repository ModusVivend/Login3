#pragma once
#include <string>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <random>
#include <chrono>
#include <map>
#include "Log.h"

#pragma comment(lib, "ws2_32.lib")

// 验证码有效期（秒）
#define VERIFICATION_CODE_EXPIRY 300 // 5分钟

// 验证码长度
#define VERIFICATION_CODE_LENGTH 6

// 验证码信息结构体
struct VerificationInfo {
    std::string code;             // 验证码
    long long expiryTime;         // 过期时间戳
    int attemptCount;             // 尝试次数
    bool isUsed;                  // 是否已使用

    VerificationInfo() : attemptCount(0), isUsed(false) {}
};

class SmtpManager {
private:
    // 最大验证尝试次数
    enum { MAX_VERIFICATION_ATTEMPTS = 3 };
    
    // SMTP服务器设置
    std::string m_smtpServer;
    int m_smtpPort;
    std::string m_smtpUsername;
    std::string m_smtpPassword;
    bool m_useSSL;

    // 验证码存储
    std::map<std::string, VerificationInfo> m_verificationCodes; // key: 用户名或邮箱

    // 日志管理器
    LogManager* m_logManager;

    // 验证码冷却时间
    int m_cooldownSeconds; // 两次发送验证码的冷却时间（秒）
    std::map<std::string, long long> m_lastSendTime; // 记录每个邮箱的最后发送时间

    // 生成随机验证码
    std::string GenerateRandomCode(int length = VERIFICATION_CODE_LENGTH);
    std::string GenerateVerificationCode(); // 生成验证码的封装方法
    void StoreVerificationCode(const std::string& key, const std::string& code); // 存储验证码

    // 获取当前时间戳
    long long GetCurrentTimestamp();

    // 清理过期的验证码
    void CleanupExpiredCodes();

    // SMTP通信方法
    bool ConnectToSmtpServer(std::string* errorMsg = nullptr);
// 发送SMTP命令
    bool SendSmtpCommand(SOCKET socket, const std::string& command, int expectedResponseCode, std::string* errorMsg = nullptr);
    
    // 验证字符串是否为有效的Base64编码
    bool Base64Validate(const std::string& str);
    bool SendSmtpEmail(const std::string& recipientEmail, const std::string& subject, const std::string& body, std::string* errorMsg = nullptr);
    bool IsInCooldown(const std::string& email); // 检查是否在冷却期内
    void UpdateLastSendTime(const std::string& email); // 更新最后发送时间

public:
    SmtpManager();
    ~SmtpManager();

    // 设置SMTP服务器信息
    void SetSmtpServer(const std::string& server, int port, const std::string& username, const std::string& password, bool useSSL = false);

    // 设置日志管理器
    void SetLogManager(LogManager* logManager) { m_logManager = logManager; }

    // 发送验证码到用户邮箱
    bool SendVerificationCode(const std::string& username, const std::string& email, std::string* errorMsg = nullptr);

    // 验证用户输入的验证码
    bool VerifyCode(const std::string& username, const std::string& code);

    // 检查验证码是否过期
    bool IsCodeExpired(const std::string& username);

    // 检查验证码尝试次数是否超过限制
    bool IsAttemptLimitExceeded(const std::string& username);

    // 重置用户的验证码
    void ResetUserCode(const std::string& username);

    // 获取验证码剩余有效期（秒）
    int GetRemainingTime(const std::string& username);
};