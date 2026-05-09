#pragma once
#include <string>
#include <memory>

// OTP发送方式枚举
enum class OTPSendMethod {
    EMAIL,    // 邮件发送
    SMS       // 短信发送
};

// OTP状态枚举
enum class OTPStatus {
    PENDING,      // 待验证
    VERIFIED,     // 已验证
    EXPIRED,      // 已过期
    CONSUMED      // 已使用
};

// OTP信息结构体
struct OTPInfo {
    std::string code;           // OTP码
    std::string target;         // 目标地址（邮箱/手机号）
    OTPSendMethod method;       // 发送方式
    uint64_t timestamp;         // 生成时间戳
    uint64_t expiryTime;        // 过期时间戳
    OTPStatus status;           // 当前状态
    int attemptCount;           // 尝试次数
    int maxAttempts;            // 最大尝试次数
    std::string purpose;        // 用途（注册/登录/重置密码等）
    std::string userData;       // 用户数据（用户名等）

    OTPInfo() : method(OTPSendMethod::EMAIL), timestamp(0), expiryTime(0), 
                status(OTPStatus::PENDING), attemptCount(0), maxAttempts(3) {}
};

// OTP提供者接口
class IOTPProvider {
public:
    virtual ~IOTPProvider() = default;
    
    // 发送OTP
    virtual bool SendOTP(const std::string& target, const std::string& code, std::string* errorMsg = nullptr) = 0;
    
    // 获取提供者类型
    virtual OTPSendMethod GetMethod() const = 0;
    
    // 验证目标地址格式
    virtual bool ValidateTarget(const std::string& target) const = 0;
    
    // 获取提供者名称
    virtual std::string GetProviderName() const = 0;
    
    // 克隆提供者
    virtual std::unique_ptr<IOTPProvider> Clone() const = 0;
};

// 邮件OTP提供者
class EmailOTPProvider : public IOTPProvider {
private:
    class SmtpManagerWrapper;  // 前向声明
    std::unique_ptr<SmtpManagerWrapper> m_smtpWrapper;

public:
    EmailOTPProvider();
    virtual ~EmailOTPProvider();

    // 设置SMTP配置
    void SetSmtpConfig(const std::string& server, int port, const std::string& username, 
                      const std::string& password, bool useSSL = false);

    // IOTPProvider 实现
    virtual bool SendOTP(const std::string& email, const std::string& code, std::string* errorMsg = nullptr) override;
    virtual OTPSendMethod GetMethod() const override { return OTPSendMethod::EMAIL; }
    virtual bool ValidateTarget(const std::string& email) const override;
    virtual std::string GetProviderName() const override { return "邮件OTP提供者"; }
    virtual std::unique_ptr<IOTPProvider> Clone() const override;

private:
    void InitSmtpManager();
    static bool IsValidEmail(const std::string& email);
};

// 短信OTP提供者（模拟实现）
class SMSOTPProvider : public IOTPProvider {
private:
    std::string m_apiKey;
    std::string m_apiSecret;
    std::string m_senderId;

public:
    SMSOTPProvider();
    SMSOTPProvider(const std::string& apiKey, const std::string& apiSecret, const std::string& senderId);

    // IOTPProvider 实现
    virtual bool SendOTP(const std::string& phone, const std::string& code, std::string* errorMsg = nullptr) override;
    virtual OTPSendMethod GetMethod() const override { return OTPSendMethod::SMS; }
    virtual bool ValidateTarget(const std::string& phone) const override;
    virtual std::string GetProviderName() const override { return "短信OTP提供者"; }
    virtual std::unique_ptr<IOTPProvider> Clone() const override;

private:
    bool SendSMS(const std::string& phone, const std::string& message, std::string* errorMsg);
    static bool IsValidPhoneNumber(const std::string& phone);
};