#include "pch.h"
#include "OTPSessionManager.h"
#include <regex>
#include <sstream>
#include <iomanip>
#include <random>
#include <chrono>
#include <algorithm>
#include <iostream>

// 静态成员初始化
OTPSessionManager* OTPSessionManager::s_instance = nullptr;
std::mutex OTPSessionManager::s_instanceMutex;

OTPSessionManager::OTPSessionManager() : m_running(false) {
    // 启动清理线程
    m_running = true;
    m_cleanupThread = std::thread(&OTPSessionManager::CleanupWorker, this);
}

OTPSessionManager::~OTPSessionManager() {
    // 停止清理线程
    m_running = false;
    if (m_cleanupThread.joinable()) {
        m_cleanupThread.join();
    }
}

OTPSessionManager* OTPSessionManager::GetInstance() {
    std::lock_guard<std::mutex> lock(s_instanceMutex);
    if (s_instance == nullptr) {
        s_instance = new OTPSessionManager();
    }
    return s_instance;
}

void OTPSessionManager::DestroyInstance() {
    std::lock_guard<std::mutex> lock(s_instanceMutex);
    if (s_instance != nullptr) {
        delete s_instance;
        s_instance = nullptr;
    }
}

void OTPSessionManager::SetEmailProvider(std::unique_ptr<IOTPProvider> provider) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);
    m_emailProvider = std::move(provider);
}

void OTPSessionManager::SetSMSProvider(std::unique_ptr<IOTPProvider> provider) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);
    m_smsProvider = std::move(provider);
}

std::string OTPSessionManager::GenerateAndSendOTP(const std::string& userId, const std::string& target, 
                                                OTPSendMethod method, const std::string& purpose,
                                                std::string* errorMsg) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);

    // 验证目标地址格式
    IOTPProvider* provider = nullptr;
    if (method == OTPSendMethod::EMAIL) {
        provider = m_emailProvider.get();
        if (!provider || !provider->ValidateTarget(target)) {
            if (errorMsg) {
                *errorMsg = "无效的邮箱地址";
            }
            return "";
        }
    }
    else if (method == OTPSendMethod::SMS) {
        provider = m_smsProvider.get();
        if (!provider || !provider->ValidateTarget(target)) {
            if (errorMsg) {
                *errorMsg = "无效的手机号码";
            }
            return "";
        }
    }

    // 生成OTP码和会话ID
    std::string otpCode = GenerateOTPCode(6);
    std::string sessionId = GenerateSessionId();

    // 创建OTP信息
    OTPInfo otpInfo;
    otpInfo.code = otpCode;
    otpInfo.target = target;
    otpInfo.method = method;
    otpInfo.timestamp = GetCurrentTimestamp();
    otpInfo.expiryTime = otpInfo.timestamp + 300; // 5分钟过期
    otpInfo.status = OTPStatus::PENDING;
    otpInfo.attemptCount = 0;
    otpInfo.maxAttempts = 3;
    otpInfo.purpose = purpose;
    otpInfo.userData = userId;

    // 发送OTP
    bool sent = SendOTPToTarget(target, otpCode, method, errorMsg);
    if (!sent) {
        return "";
    }

    // 存储会话信息
    m_otpSessions[sessionId] = otpInfo;
    m_userTargets[userId] = target;

    // 记录日志（如果有日志管理器的话）
    std::cout << "[OTP] 生成OTP - 会话ID: " << sessionId 
              << ", 用户ID: " << userId 
              << ", 目标: " << target 
              << ", 目的: " << purpose << std::endl;

    return sessionId;
}

bool OTPSessionManager::VerifyOTP(const std::string& sessionId, const std::string& code, std::string* errorMsg) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);

    auto it = m_otpSessions.find(sessionId);
    if (it == m_otpSessions.end()) {
        if (errorMsg) {
            *errorMsg = "无效的会话ID";
        }
        return false;
    }

    OTPInfo& otpInfo = it->second;

    // 检查OTP状态
    if (otpInfo.status != OTPStatus::PENDING) {
        if (errorMsg) {
            switch (otpInfo.status) {
                case OTPStatus::VERIFIED:
                    *errorMsg = "验证码已经验证过";
                    break;
                case OTPStatus::EXPIRED:
                    *errorMsg = "验证码已过期";
                    break;
                case OTPStatus::CONSUMED:
                    *errorMsg = "验证码已被使用";
                    break;
                default:
                    *errorMsg = "验证码状态异常";
            }
        }
        return false;
    }

    // 检查是否过期
    if (IsOTPExpired(sessionId)) {
        otpInfo.status = OTPStatus::EXPIRED;
        if (errorMsg) {
            *errorMsg = "验证码已过期";
        }
        return false;
    }

    // 检查尝试次数
    if (otpInfo.attemptCount >= otpInfo.maxAttempts) {
        if (errorMsg) {
            *errorMsg = "尝试次数过多，验证码已锁定";
        }
        return false;
    }

    // 验证OTP码
    otpInfo.attemptCount++;
    if (otpInfo.code == code) {
        otpInfo.status = OTPStatus::VERIFIED;
        
        // 调用状态变更回调
        if (OnOTPStatusChanged) {
            OnOTPStatusChanged(sessionId, OTPStatus::VERIFIED);
        }

        std::cout << "[OTP] OTP验证成功 - 会话ID: " << sessionId << std::endl;
        return true;
    }
    else {
        if (errorMsg) {
            *errorMsg = "验证码错误，剩余尝试次数: " + std::to_string(otpInfo.maxAttempts - otpInfo.attemptCount);
        }
        return false;
    }
}

OTPStatus OTPSessionManager::GetOTPStatus(const std::string& sessionId) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);
    
    auto it = m_otpSessions.find(sessionId);
    if (it == m_otpSessions.end()) {
        return OTPStatus::EXPIRED;
    }

    OTPInfo& otpInfo = it->second;
    
    // 检查是否过期
    if (otpInfo.timestamp == 0) {
        return otpInfo.status;
    }

    uint64_t currentTime = GetCurrentTimestamp();
    if (currentTime > otpInfo.expiryTime) {
        otpInfo.status = OTPStatus::EXPIRED;
    }

    return otpInfo.status;
}

bool OTPSessionManager::IsOTPExpired(const std::string& sessionId) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);
    
    auto it = m_otpSessions.find(sessionId);
    if (it == m_otpSessions.end()) {
        return true;
    }

    uint64_t currentTime = GetCurrentTimestamp();
    return currentTime > it->second.expiryTime;
}

bool OTPSessionManager::IsOTPVerified(const std::string& sessionId) {
    return GetOTPStatus(sessionId) == OTPStatus::VERIFIED;
}

void OTPSessionManager::CleanupExpiredSessions() {
    std::lock_guard<std::mutex> lock(m_sessionMutex);
    
    uint64_t currentTime = GetCurrentTimestamp();
    auto it = m_otpSessions.begin();

    while (it != m_otpSessions.end()) {
        if (currentTime > it->second.expiryTime || it->second.status == OTPStatus::CONSUMED) {
            std::cout << "[OTP] 清理过期会话 - 会话ID: " << it->first << std::endl;
            it = m_otpSessions.erase(it);
        }
        else {
            ++it;
        }
    }
}

std::string OTPSessionManager::GetUserTarget(const std::string& userId) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);
    
    auto it = m_userTargets.find(userId);
    if (it != m_userTargets.end()) {
        return it->second;
    }
    return "";
}

void OTPSessionManager::RemoveSession(const std::string& sessionId) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);
    
    m_otpSessions.erase(sessionId);
}

std::string OTPSessionManager::GenerateOTPCode(int length) {
    const std::string chars = "0123456789";
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, static_cast<int>(chars.length()) - 1);

    std::string code;
    for (int i = 0; i < length; ++i) {
        code += chars[dis(gen)];
    }
    return code;
}

std::string OTPSessionManager::GenerateSessionId() {
    auto now = std::chrono::high_resolution_clock::now();
    auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
    
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<unsigned long long> dis(0, UINT64_MAX);
    
    std::stringstream ss;
    ss << std::hex << nanos << "_" << dis(gen);
    return ss.str();
}

void OTPSessionManager::SetUserTarget(const std::string& userId, const std::string& target) {
    std::lock_guard<std::mutex> lock(m_sessionMutex);
    m_userTargets[userId] = target;
}

void OTPSessionManager::CleanupWorker() {
    while (m_running) {
        std::this_thread::sleep_for(std::chrono::minutes(5)); // 每5分钟清理一次
        
        if (!m_running) break;
        
        CleanupExpiredSessions();
    }
}

uint64_t OTPSessionManager::GetCurrentTimestamp() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

bool OTPSessionManager::SendOTPToTarget(const std::string& target, const std::string& code, OTPSendMethod method, std::string* errorMsg) {
    IOTPProvider* provider = nullptr;
    
    if (method == OTPSendMethod::EMAIL) {
        provider = m_emailProvider.get();
    } else if (method == OTPSendMethod::SMS) {
        provider = m_smsProvider.get();
    }

    if (!provider) {
        if (errorMsg) {
            *errorMsg = "OTP提供者未配置";
        }
        return false;
    }

    return provider->SendOTP(target, code, errorMsg);
}