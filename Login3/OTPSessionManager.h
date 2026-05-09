#pragma once
#include "OTPProvider.h"
#include <map>
#include <string>
#include <memory>
#include <mutex>
#include <thread>
#include <functional>

// OTP会话管理器
class OTPSessionManager {
private:
    static OTPSessionManager* s_instance;
    static std::mutex s_instanceMutex;

    std::map<std::string, OTPInfo> m_otpSessions;  // 会话ID -> OTP信息
    std::map<std::string, std::string> m_userTargets;  // 用户名 -> 目标地址
    std::mutex m_sessionMutex;
    std::unique_ptr<IOTPProvider> m_emailProvider;
    std::unique_ptr<IOTPProvider> m_smsProvider;

    // 清理过期会话的定时器
    std::thread m_cleanupThread;
    bool m_running;

    // 私有构造函数
    OTPSessionManager();

public:
    // 单例模式
    static OTPSessionManager* GetInstance();
    static void DestroyInstance();

    virtual ~OTPSessionManager();

    // 配置OTP提供者
    void SetEmailProvider(std::unique_ptr<IOTPProvider> provider);
    void SetSMSProvider(std::unique_ptr<IOTPProvider> provider);

    // 生成并发送OTP
    std::string GenerateAndSendOTP(const std::string& userId, const std::string& target, 
                                  OTPSendMethod method, const std::string& purpose,
                                  std::string* errorMsg = nullptr);

    // 验证OTP
    bool VerifyOTP(const std::string& sessionId, const std::string& code, std::string* errorMsg = nullptr);

    // 检查OTP状态
    OTPStatus GetOTPStatus(const std::string& sessionId);
    bool IsOTPExpired(const std::string& sessionId);
    bool IsOTPVerified(const std::string& sessionId);

    // 清理过期会话
    void CleanupExpiredSessions();

    // 获取用户的目标地址
    std::string GetUserTarget(const std::string& userId);

    // 删除会话
    void RemoveSession(const std::string& sessionId);

    // 生成随机OTP码
    std::string GenerateOTPCode(int length = 6);

    // 生成会话ID
    std::string GenerateSessionId();

    // 验证邮箱格式
    static bool IsValidEmail(const std::string& email);

    // 验证手机号格式
    static bool IsValidPhoneNumber(const std::string& phone);

    // 设置用户目标地址
    void SetUserTarget(const std::string& userId, const std::string& target);

    // 事件回调
    std::function<void(const std::string& sessionId, OTPStatus status)> OnOTPStatusChanged;

private:
    // 清理线程函数
    void CleanupWorker();

    // 获取当前时间戳
    uint64_t GetCurrentTimestamp();

    // 发送OTP
    bool SendOTPToTarget(const std::string& target, const std::string& code, OTPSendMethod method, std::string* errorMsg);
};