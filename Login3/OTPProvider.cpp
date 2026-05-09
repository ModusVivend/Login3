#include "pch.h"
#include "OTPProvider.h"
#include "SmtpManager.h"
#include <regex>
#include <sstream>
#include <iostream>
#include <thread>
#include <chrono>
#include <random>
#include <algorithm>

// 邮件OTP提供者
class EmailOTPProvider::SmtpManagerWrapper {
private:
    std::unique_ptr<SmtpManager> m_smtpManager;

public:
    SmtpManagerWrapper() : m_smtpManager(std::make_unique<SmtpManager>()) {}
    virtual ~SmtpManagerWrapper() = default;

    void SetSmtpConfig(const std::string& server, int port, const std::string& username, 
                      const std::string& password, bool useSSL) {
        m_smtpManager->SetSmtpServer(server, port, username, password, useSSL);
    }

    bool SendEmail(const std::string& to, const std::string& subject, const std::string& body, std::string* errorMsg) {
        try {
            // 简化实现，实际项目中应该调用SmtpManager的发送功能
            std::cout << "[邮件发送]" << std::endl;
            std::cout << "收件人: " << to << std::endl;
            std::cout << "主题: " << subject << std::endl;
            std::cout << "内容: " << body << std::endl;

            // 这里应该调用实际的SmtpManager发送方法
            // 暂时返回成功
            return true;
        }
        catch (const std::exception& e) {
            if (errorMsg) {
                *errorMsg = std::string("邮件发送失败: ") + e.what();
            }
            return false;
        }
    }
};

EmailOTPProvider::EmailOTPProvider() 
    : m_smtpWrapper(std::make_unique<SmtpManagerWrapper>()) {
    // 默认配置
    InitSmtpManager();
}

EmailOTPProvider::~EmailOTPProvider() = default;

void EmailOTPProvider::SetSmtpConfig(const std::string& server, int port, const std::string& username, 
                                    const std::string& password, bool useSSL) {
    m_smtpWrapper->SetSmtpConfig(server, port, username, password, useSSL);
}

bool EmailOTPProvider::SendOTP(const std::string& email, const std::string& code, std::string* errorMsg) {
    try {
        // 构建邮件内容
        std::stringstream subject;
        subject << "您的登录验证码 - " << code;

        std::stringstream body;
        body << "尊敬的用户，\n\n";
        body << "您的验证码是: " << code << "\n\n";
        body << "此验证码5分钟内有效，请勿泄露给他人。\n\n";
        body << "如果您没有请求此验证码，请忽略此邮件。\n\n";
        body << "祝好！\n";
        body << "Login3系统";

        // 发送邮件
        return m_smtpWrapper->SendEmail(email, subject.str(), body.str(), errorMsg);
    }
    catch (const std::exception& e) {
        if (errorMsg) {
            *errorMsg = std::string("邮件发送异常: ") + e.what();
        }
        return false;
    }
}

bool EmailOTPProvider::ValidateTarget(const std::string& email) const {
    return IsValidEmail(email);
}

void EmailOTPProvider::InitSmtpManager() {
    // 使用默认的SMTP配置
    m_smtpWrapper->SetSmtpConfig("smtp.163.com", 25, "13905176397@163.com", "HYZD539dgxe7CnMQ", false);
}

std::unique_ptr<IOTPProvider> EmailOTPProvider::Clone() const {
    auto clone = std::make_unique<EmailOTPProvider>();
    // 复制SMTP配置
    // 这里需要通过私有方法或公共接口获取当前配置
    // 暂时使用默认配置
    return clone;
}

// 短信OTP提供者
SMSOTPProvider::SMSOTPProvider() 
    : m_apiKey(""), m_apiSecret(""), m_senderId("Login3") {
}

SMSOTPProvider::SMSOTPProvider(const std::string& apiKey, const std::string& apiSecret, const std::string& senderId)
    : m_apiKey(apiKey), m_apiSecret(apiSecret), m_senderId(senderId) {
}

bool SMSOTPProvider::SendOTP(const std::string& phone, const std::string& code, std::string* errorMsg) {
    std::stringstream message;
    message << "您的登录验证码: " << code << "，5分钟内有效。【Login3】";

    return SendSMS(phone, message.str(), errorMsg);
}

bool SMSOTPProvider::ValidateTarget(const std::string& phone) const {
    return IsValidPhoneNumber(phone);
}

bool SMSOTPProvider::SendSMS(const std::string& phone, const std::string& message, std::string* errorMsg) {
    try {
        // 模拟短信发送（在实际项目中需要集成真实的短信服务提供商）
        std::cout << "[短信发送]" << std::endl;
        std::cout << "手机号: " << phone << std::endl;
        std::cout << "内容: " << message << std::endl;
        std::cout << "API密钥: " << m_apiKey << std::endl;
        std::cout << "发送者ID: " << m_senderId << std::endl;

        // 模拟网络请求
        std::cout << "正在连接短信服务提供商..." << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));  // 模拟网络延迟

        // 随机决定成功或失败（用于测试）
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, 9);
        
        // 90%的成功率
        if (dis(gen) != 0) {
            std::cout << "短信发送成功" << std::endl;
            return true;
        }
        else {
            if (errorMsg) {
                *errorMsg = "短信服务暂时不可用，请稍后重试";
            }
            return false;
        }
    }
    catch (const std::exception& e) {
        if (errorMsg) {
            *errorMsg = std::string("短信发送异常: ") + e.what();
        }
        return false;
    }
}

std::unique_ptr<IOTPProvider> SMSOTPProvider::Clone() const {
    auto clone = std::make_unique<SMSOTPProvider>(m_apiKey, m_apiSecret, m_senderId);
    return clone;
}

// 工具函数实现
bool EmailOTPProvider::IsValidEmail(const std::string& email) {
    if (email.empty()) return false;

    // 基本邮箱格式验证
    const std::regex emailRegex(R"([a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,})");
    return std::regex_match(email, emailRegex);
}

bool SMSOTPProvider::IsValidPhoneNumber(const std::string& phone) {
    if (phone.empty()) return false;

    // 移除可能的空格和连字符
    std::string cleanPhone = phone;
    cleanPhone.erase(std::remove(cleanPhone.begin(), cleanPhone.end(), ' '), cleanPhone.end());
    cleanPhone.erase(std::remove(cleanPhone.begin(), cleanPhone.end(), '-'), cleanPhone.end());
    cleanPhone.erase(std::remove(cleanPhone.begin(), cleanPhone.end(), '('), cleanPhone.end());
    cleanPhone.erase(std::remove(cleanPhone.begin(), cleanPhone.end(), ')'), cleanPhone.end());

    // 检查是否为中国手机号格式（以1开头的11位数字）
    const std::regex phoneRegex(R"(^1[3-9]\d{9}$)");
    return std::regex_match(cleanPhone, phoneRegex);
}