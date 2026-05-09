#include "pch.h"
#include "SmtpManager.h"
#include <Windows.h>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <random>

SmtpManager::SmtpManager() :
    m_smtpServer("smtp.163.com"),
    m_smtpPort(25),
    m_smtpUsername("13905176397@163.com"),
    m_smtpPassword("HYZD539dgxe7CnMQ"),
    m_useSSL(false),
    m_logManager(nullptr),
    m_cooldownSeconds(60) // 设置60秒的冷却时间
{
    // 初始化Winsock
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "Winsock initialization failed" << std::endl;
    }
}

SmtpManager::~SmtpManager()
{
    // 清理Winsock
    WSACleanup();
}

void SmtpManager::SetSmtpServer(const std::string& server, int port, const std::string& username, const std::string& password, bool useSSL)
{
    m_smtpServer = server;
    m_smtpPort = port;
    m_smtpUsername = username;
    m_smtpPassword = password;
    m_useSSL = useSSL;
}

std::string SmtpManager::GenerateRandomCode(int length)
{
    // 使用当前时间作为随机数种子
    auto now = std::chrono::high_resolution_clock::now();
    auto seed = now.time_since_epoch().count();
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> distribution(0, 9);

    std::string code;
    for (int i = 0; i < length; ++i) {
        code += std::to_string(distribution(generator));
    }

    return code;
}

std::string SmtpManager::GenerateVerificationCode()
{
    // 直接调用现有的GenerateRandomCode方法
    return GenerateRandomCode(VERIFICATION_CODE_LENGTH);
}

void SmtpManager::StoreVerificationCode(const std::string& key, const std::string& code)
{
    // 获取当前时间戳
    long long currentTime = GetCurrentTimestamp();

    // 创建或更新验证码信息
    VerificationInfo& info = m_verificationCodes[key];
    info.code = code;
    info.expiryTime = currentTime + VERIFICATION_CODE_EXPIRY;
    info.attemptCount = 0;
    info.isUsed = false;

    // 添加调试输出
    std::cout << "验证码已存储: 键=" << key << ", 验证码=" << code << ", 过期时间=" << info.expiryTime << std::endl;
}

bool SmtpManager::IsInCooldown(const std::string& email)
{
    // 检查该邮箱是否有记录
    auto it = m_lastSendTime.find(email);
    if (it == m_lastSendTime.end()) {
        return false; // 没有发送记录，不在冷却期
    }

    // 计算时间差
    long long currentTime = GetCurrentTimestamp();
    long long timeDiff = currentTime - it->second;

    // 如果时间差小于冷却时间，则在冷却期内
    return timeDiff < m_cooldownSeconds;
}

void SmtpManager::UpdateLastSendTime(const std::string& email)
{
    // 更新最后发送时间为当前时间
    m_lastSendTime[email] = GetCurrentTimestamp();
}

long long SmtpManager::GetCurrentTimestamp()
{
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::seconds>(duration).count();
}

void SmtpManager::CleanupExpiredCodes()
{
    long long currentTime = GetCurrentTimestamp();
    auto it = m_verificationCodes.begin();

    while (it != m_verificationCodes.end()) {
        if (it->second.expiryTime < currentTime || it->second.isUsed) {
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", "清理过期验证码", it->first.c_str());
            }
            it = m_verificationCodes.erase(it);
        }
        else {
            ++it;
        }
    }
}

bool SmtpManager::ConnectToSmtpServer(std::string* errorMsg)
{
    try {
        // 清理过期的验证码
        CleanupExpiredCodes();

        // 记录连接信息
        std::string connectionInfo = "SMTP服务器: " + m_smtpServer + ":" + std::to_string(m_smtpPort) + ", 使用SSL: " + (m_useSSL ? "是" : "否");
        std::cout << "\n===== SMTP连接测试 =====" << std::endl;
        std::cout << connectionInfo << std::endl;

        // 创建套接字
        std::cout << "创建套接字..." << std::endl;
        SOCKET socketDesc = socket(AF_INET, SOCK_STREAM, 0);
        if (socketDesc == INVALID_SOCKET) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "套接字创建失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[连接错误] " << errMsg << std::endl;
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg + "\n" + connectionInfo;
            }
            return false;
        }
        std::cout << "套接字创建成功" << std::endl;

        // 设置服务器地址
        std::cout << "解析服务器地址..." << std::endl;
        struct addrinfo hints, * res;
        ZeroMemory(&hints, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        std::string portStr = std::to_string(m_smtpPort);
        if (getaddrinfo(m_smtpServer.c_str(), portStr.c_str(), &hints, &res) != 0) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "获取SMTP服务器地址失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[连接错误] " << errMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg + "\n" + connectionInfo;
            }
            return false;
        }
        std::cout << "服务器地址解析成功" << std::endl;

        // 连接到服务器
        std::cout << "连接到SMTP服务器..." << std::endl;
        if (connect(socketDesc, res->ai_addr, (int)res->ai_addrlen) < 0) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "SMTP服务器连接失败，错误码: " + std::to_string(errorCode);
            std::string details = "\n";
            std::cerr << "[连接错误] " << errMsg << std::endl;

            // 根据错误码提供更具体的建议
            if (errorCode == WSAETIMEDOUT) {
                details += "可能的原因：\n";
                details += "1. 服务器地址或端口不正确\n";
                details += "2. 网络连接问题\n";
                details += "3. 防火墙阻止了连接";
                std::cout << "[提示] 连接超时，可能的原因：" << std::endl;
                std::cout << "  1. 服务器地址或端口不正确" << std::endl;
                std::cout << "  2. 网络连接问题" << std::endl;
                std::cout << "  3. 防火墙阻止了连接" << std::endl;
            }
            else if (errorCode == WSAECONNREFUSED) {
                details += "可能的原因：\n";
                details += "1. 服务器未运行SMTP服务\n";
                details += "2. 端口号错误（请检查是否使用了正确的端口）\n";
                details += "3. 服务器防火墙阻止了连接";
                std::cout << "[提示] 连接被拒绝，可能的原因：" << std::endl;
                std::cout << "  1. 服务器未运行SMTP服务" << std::endl;
                std::cout << "  2. 端口号错误" << std::endl;
                std::cout << "  3. 服务器防火墙阻止了连接" << std::endl;
            }
            else {
                details += "请检查网络连接和SMTP服务器配置";
            }

            closesocket(socketDesc);
            freeaddrinfo(res);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg + details + "\n" + connectionInfo;
            }
            return false;
        }
        std::cout << "服务器连接成功" << std::endl;
        freeaddrinfo(res);

        // 接收服务器欢迎消息
        std::cout << "接收服务器欢迎消息..." << std::endl;
        char buffer[1024] = { 0 };
        int bytesRead = recv(socketDesc, buffer, sizeof(buffer), 0);
        if (bytesRead < 0) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "接收服务器欢迎消息失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[连接错误] " << errMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg + "\n" + connectionInfo;
            }
            return false;
        }

        // 检查响应码是否为220（服务就绪）
        std::string response(buffer, bytesRead);
        std::cout << "收到欢迎消息: " << response << std::endl;

        if (response.substr(0, 3) != "220") {
            std::string errMsg = "服务器欢迎消息异常: " + response.substr(0, 100); // 限制长度
            std::cerr << "[连接错误] " << errMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), response.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg + "\n" + connectionInfo;
            }
            return false;
        }

        std::cout << "欢迎消息验证通过" << std::endl;

        // 关闭套接字（这个方法只是测试连接，实际发送邮件时会重新创建连接）
        closesocket(socketDesc);
        std::cout << "连接测试完成，连接成功！" << std::endl;
        std::cout << "========================" << std::endl;

        return true;
    }
    catch (const std::exception& e) {
        std::string errMsg = "SMTP连接异常: " + std::string(e.what());
        std::cerr << "[连接异常] " << errMsg << std::endl;
        if (m_logManager) {
            m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), e.what());
        }
        if (errorMsg) {
            *errorMsg = errMsg;
        }
        return false;
    }
}

bool SmtpManager::SendSmtpCommand(SOCKET socket, const std::string& command, int expectedResponseCode, std::string* errorMsg)
{
    try {
        // 准备要显示的命令（隐藏密码等敏感信息）
        std::string displayCommand = command;
        // 检查是否是密码命令（通常在AUTH LOGIN后发送）
        if (displayCommand.length() > 0 && displayCommand[displayCommand.length() - 2] == '\r' && displayCommand[displayCommand.length() - 1] == '\n') {
            // 移除最后的\r\n以便检查
            std::string trimmedCommand = displayCommand.substr(0, displayCommand.length() - 2);
            // 如果是较长的Base64编码字符串，可能是密码
            if (trimmedCommand.length() > 20 && Base64Validate(trimmedCommand)) {
                displayCommand = "[密码内容已隐藏]\r\n";
            }
        }

        std::cout << "[命令] 发送: " << displayCommand;

        // 发送命令
        if (send(socket, command.c_str(), command.length(), 0) < 0) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "发送SMTP命令失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[命令错误] " << errMsg << std::endl;
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }

        // 接收响应
        char buffer[1024] = { 0 };
        int bytesRead = recv(socket, buffer, sizeof(buffer), 0);
        if (bytesRead < 0) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "接收SMTP响应失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[响应错误] " << errMsg << std::endl;
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }

        // 处理响应
        std::string response(buffer, bytesRead);
        std::cout << "[响应] 收到: " << response;

        // 检查响应码
        int responseCode = 0;
        try {
            std::string codeStr = response.substr(0, 3);
            // 验证响应码格式是否有效
            if (codeStr.find_first_not_of("0123456789") != std::string::npos) {
                std::string errMsg = "无效的响应码格式: " + codeStr;
                std::cerr << "[解析错误] " << errMsg << std::endl;
                if (m_logManager) {
                    m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), response.c_str());
                }
                if (errorMsg) {
                    *errorMsg = errMsg;
                }
                return false;
            }
            responseCode = std::stoi(codeStr);
        }
        catch (const std::exception& e) {
            std::string errMsg = "解析SMTP响应码失败: " + response;
            std::cerr << "[解析错误] " << errMsg << std::endl;
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), response.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }

        // 验证响应码是否匹配
        if (responseCode != expectedResponseCode) {
            std::string errMsg = "SMTP响应码不匹配: 期望=" + std::to_string(expectedResponseCode) + ", 实际=" + std::to_string(responseCode);
            std::cerr << "[响应码错误] " << errMsg << ", 完整响应: " << response << std::endl;
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), response.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg + ", 完整响应: " + response;
            }
            return false;
        }

        std::cout << "[响应码] 匹配: " << responseCode << std::endl;
        return true;
    }
    catch (const std::exception& e) {
        std::string errMsg = "SMTP命令执行异常: " + std::string(e.what());
        std::cerr << "[异常] " << errMsg << std::endl;
        if (m_logManager) {
            m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), e.what());
        }
        if (errorMsg) {
            *errorMsg = errMsg;
        }
        return false;
    }
}

// 简单的Base64验证函数，检查字符串是否可能是Base64编码
bool SmtpManager::Base64Validate(const std::string& str)
{
    // Base64字符集：A-Z, a-z, 0-9, +, /, 以及可能的=填充
    const std::string base64Chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";

    for (char c : str) {
        if (base64Chars.find(c) == std::string::npos) {
            return false;
        }
    }

    // 检查长度是否为4的倍数（Base64编码的特性）
    return (str.length() % 4 == 0);
}

// Base64编码函数 - 改进版，确保正确处理UTF-8编码的中文
std::string Base64Encode(const std::string& input) {
    const std::string base64_chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string output;
    unsigned int val = 0;
    int valb = -6; // 从-6开始，因为每次处理6位

    // 遍历输入字符串的每个字节（UTF-8是多字节编码，这里按字节处理）
    for (unsigned char c : input) {
        val = (val << 8) + c; // 将当前字节添加到val中
        valb += 8; // 增加8位

        // 当有足够的位(>=6位)时，提取Base64字符
        while (valb >= 0) {
            output.push_back(base64_chars[((val >> valb) & 0x3F)]);
            valb -= 6;
        }
    }

    // 处理剩余的位（如果有的话）
    if (valb > -6) {
        output.push_back(base64_chars[((val << 8) >> (valb + 8)) & 0x3F]);
    }

    // 添加填充字符，确保输出长度是4的倍数
    while (output.size() % 4 != 0) {
        output.push_back('=');
    }

    return output;
}

bool SmtpManager::SendSmtpEmail(const std::string& recipientEmail, const std::string& subject, const std::string& body, std::string* errorMsg)
{
    try {
        // 输出调试信息
        std::cout << "\n========================================" << std::endl;
        std::cout << "开始发送邮件..." << std::endl;
        std::cout << "SMTP服务器: " << m_smtpServer << ":" << m_smtpPort << std::endl;
        std::cout << "使用SSL: " << (m_useSSL ? "是" : "否") << std::endl;
        std::cout << "发件人: " << m_smtpUsername << std::endl;
        std::cout << "收件人: " << recipientEmail << std::endl;
        std::cout << "主题: " << subject << std::endl;
        std::cout << "========================================" << std::endl;

        // 创建套接字
        std::cout << "[1] 创建套接字..." << std::endl;
        SOCKET socketDesc = socket(AF_INET, SOCK_STREAM, 0);
        if (socketDesc == INVALID_SOCKET) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "[步骤1] 套接字创建失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[错误] " << errMsg << std::endl;
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }
        std::cout << "[1] 套接字创建成功" << std::endl;

        // 设置服务器地址
        std::cout << "[2] 解析服务器地址..." << std::endl;
        struct addrinfo hints, * res;
        ZeroMemory(&hints, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        std::string portStr = std::to_string(m_smtpPort);
        if (getaddrinfo(m_smtpServer.c_str(), portStr.c_str(), &hints, &res) != 0) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "[步骤2] 获取SMTP服务器地址失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[错误] " << errMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }
        std::cout << "[2] 服务器地址解析成功" << std::endl;

        // 连接到服务器
        std::cout << "[3] 连接到SMTP服务器..." << std::endl;
        if (connect(socketDesc, res->ai_addr, (int)res->ai_addrlen) < 0) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "[步骤3] SMTP服务器连接失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[错误] " << errMsg << std::endl;
            closesocket(socketDesc);
            freeaddrinfo(res);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }
        std::cout << "[3] 服务器连接成功" << std::endl;
        freeaddrinfo(res);

        // 接收服务器欢迎消息
        std::cout << "[4] 接收服务器欢迎消息..." << std::endl;
        char buffer[1024] = { 0 };
        if (recv(socketDesc, buffer, sizeof(buffer), 0) < 0) {
            int errorCode = WSAGetLastError();
            std::string errMsg = "[步骤4] 接收服务器欢迎消息失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[错误] " << errMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }
        std::string response(buffer);
        std::cout << "[4] 收到欢迎消息: " << response << std::endl;

        // 检查响应码是否为220（服务就绪）
        if (response.substr(0, 3) != "220") {
            std::string errMsg = "[步骤4] 服务器欢迎消息异常: " + response;
            std::cerr << "[错误] " << errMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), response.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }

        // 发送EHLO命令
        std::cout << "[5] 发送EHLO命令..." << std::endl;
        std::string ehloCommand = "EHLO localhost\r\n";
        std::string cmdErrorMsg;
        if (!SendSmtpCommand(socketDesc, ehloCommand, 250, &cmdErrorMsg)) {
            std::string errMsg = "[步骤5] EHLO命令失败: " + cmdErrorMsg;
            std::cerr << "[错误] " << errMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
            }
            if (errorMsg) {
                *errorMsg = errMsg;
            }
            return false;
        }
        std::cout << "[5] EHLO命令成功" << std::endl;

        // 注意：对于SSL连接，我们需要特殊处理
        // 由于没有OpenSSL库，对于需要SSL的端口(如465)，我们将模拟发送并输出提示
        if (m_useSSL) {
            std::cout << "[注意] 需要SSL连接，但当前实现不支持SSL加密" << std::endl;
            std::cout << "[提示] 请使用587端口(STARTTLS)或集成OpenSSL库来支持SSL连接" << std::endl;

            // 为了测试，我们可以尝试继续，或者直接返回提示
            // 这里选择继续尝试，以便观察后续可能的错误
        }

        // 如果提供了用户名和密码，进行认证
        if (!m_smtpUsername.empty() && !m_smtpPassword.empty()) {
            std::cout << "[6] 开始SMTP认证..." << std::endl;

            // 发送AUTH LOGIN命令
            std::cout << "[6.1] 发送AUTH LOGIN命令..." << std::endl;
            std::string authCommand = "AUTH LOGIN\r\n";
            if (!SendSmtpCommand(socketDesc, authCommand, 334)) {
                std::string errMsg = "[步骤6.1] AUTH LOGIN命令失败";
                std::cerr << "[错误] " << errMsg << std::endl;
                closesocket(socketDesc);
                if (m_logManager) {
                    m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpServer.c_str());
                }
                if (errorMsg) {
                    *errorMsg = errMsg;
                }
                return false;
            }
            std::cout << "[6.1] AUTH LOGIN命令成功" << std::endl;

            // 发送Base64编码的用户名
            std::cout << "[6.2] 发送用户名..." << std::endl;
            std::string usernameCommand = Base64Encode(m_smtpUsername) + "\r\n";
            if (!SendSmtpCommand(socketDesc, usernameCommand, 334)) {
                std::string errMsg = "[步骤6.2] 用户名认证失败";
                std::cerr << "[错误] " << errMsg << std::endl;
                closesocket(socketDesc);
                if (m_logManager) {
                    m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpUsername.c_str());
                }
                if (errorMsg) {
                    *errorMsg = errMsg;
                }
                return false;
            }
            std::cout << "[6.2] 用户名认证成功" << std::endl;

            // 发送Base64编码的密码
            std::cout << "[6.3] 发送密码..." << std::endl;
            std::string passwordCommand = Base64Encode(m_smtpPassword) + "\r\n";
            if (!SendSmtpCommand(socketDesc, passwordCommand, 235)) {
                std::string errMsg = "[步骤6.3] 密码认证失败";
                std::cerr << "[错误] " << errMsg << std::endl;
                closesocket(socketDesc);
                if (m_logManager) {
                    m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errMsg.c_str(), m_smtpUsername.c_str());
                }
                if (errorMsg) {
                    *errorMsg = errMsg;
                }
                return false;
            }
            std::cout << "[6.3] 密码认证成功" << std::endl;
            std::cout << "[6] SMTP认证完成" << std::endl;
        }

        // 发送MAIL FROM命令
        std::cout << "[7] 发送MAIL FROM命令..." << std::endl;
        std::string mailFromCommand = "MAIL FROM: <" + m_smtpUsername + ">\r\n";
        if (!SendSmtpCommand(socketDesc, mailFromCommand, 250)) {
            std::string errorMsg = "MAIL FROM命令失败";
            std::cerr << "[错误] " << errorMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errorMsg.c_str(), m_smtpUsername.c_str());
            }
            return false;
        }
        std::cout << "[7] MAIL FROM命令成功" << std::endl;

        // 发送RCPT TO命令
        std::cout << "[8] 发送RCPT TO命令..." << std::endl;
        std::string rcptToCommand = "RCPT TO: <" + recipientEmail + ">\r\n";
        if (!SendSmtpCommand(socketDesc, rcptToCommand, 250)) {
            std::string errorMsg = "RCPT TO命令失败";
            std::cerr << "[错误] " << errorMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errorMsg.c_str(), recipientEmail.c_str());
            }
            return false;
        }
        std::cout << "[8] RCPT TO命令成功" << std::endl;

        // 发送DATA命令
        std::cout << "[9] 发送DATA命令..." << std::endl;
        std::string dataCommand = "DATA\r\n";
        if (!SendSmtpCommand(socketDesc, dataCommand, 354)) {
            std::string errorMsg = "DATA命令失败";
            std::cerr << "[错误] " << errorMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errorMsg.c_str(), recipientEmail.c_str());
            }
            return false;
        }
        std::cout << "[9] DATA命令成功" << std::endl;

        // 准备邮件内容
        std::cout << "[10] 准备邮件内容..." << std::endl;
        std::string emailContent;

        // 确保发件人、收件人正确设置
        emailContent += "From: <" + m_smtpUsername + ">\r\n";
        emailContent += "To: <" + recipientEmail + ">\r\n";

        // 确保主题使用UTF-8编码并正确Base64编码
        emailContent += "Subject: =?UTF-8?B?" + Base64Encode(subject) + "?=\r\n";

        // 完善MIME头信息，确保正确设置UTF-8编码
        emailContent += "MIME-Version: 1.0\r\n";
        emailContent += "Content-Type: text/plain; charset=utf-8; format=flowed\r\n";
        emailContent += "Content-Transfer-Encoding: base64\r\n";
        emailContent += "Content-Disposition: inline\r\n";

        // 添加空行分隔邮件头和正文
        emailContent += "\r\n";

        // 确保正文正确Base64编码
        emailContent += Base64Encode(body);
        emailContent += "\r\n.\r\n";

        std::cout << "[10] 邮件内容准备完成" << std::endl;

        // 发送邮件内容
        std::cout << "[11] 发送邮件内容..." << std::endl;
        if (send(socketDesc, emailContent.c_str(), emailContent.length(), 0) < 0) {
            int errorCode = WSAGetLastError();
            std::string errorMsg = "发送邮件内容失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[错误] " << errorMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errorMsg.c_str(), recipientEmail.c_str());
            }
            return false;
        }

        // 接收DATA响应
        std::cout << "[12] 接收DATA响应..." << std::endl;
        ZeroMemory(buffer, sizeof(buffer));
        if (recv(socketDesc, buffer, sizeof(buffer), 0) < 0) {
            int errorCode = WSAGetLastError();
            std::string errorMsg = "接收DATA响应失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[错误] " << errorMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errorMsg.c_str(), recipientEmail.c_str());
            }
            return false;
        }
        response = buffer;
        std::cout << "[12] 收到DATA响应: " << response << std::endl;

        if (response.substr(0, 3) != "250") {
            std::string errorMsg = "DATA响应异常: " + response;
            std::cerr << "[错误] " << errorMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errorMsg.c_str(), response.c_str());
            }
            return false;
        }

        // 发送QUIT命令
        std::cout << "[13] 发送QUIT命令..." << std::endl;
        std::string quitCommand = "QUIT\r\n";
        if (send(socketDesc, quitCommand.c_str(), quitCommand.length(), 0) < 0) {
            int errorCode = WSAGetLastError();
            std::string errorMsg = "发送QUIT命令失败，错误码: " + std::to_string(errorCode);
            std::cerr << "[错误] " << errorMsg << std::endl;
            closesocket(socketDesc);
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errorMsg.c_str(), m_smtpServer.c_str());
            }
            return false;
        }

        // 接收QUIT响应
        ZeroMemory(buffer, sizeof(buffer));
        recv(socketDesc, buffer, sizeof(buffer), 0);
        std::cout << "[13] 收到QUIT响应: " << buffer << std::endl;

        // 关闭套接字
        closesocket(socketDesc);
        std::cout << "[14] 套接字已关闭" << std::endl;

        // 记录日志
        if (m_logManager) {
            m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", "邮件发送成功", recipientEmail.c_str());
        }

        // 输出发送成功信息到控制台
        std::cout << "\n----------------------------------------" << std::endl;
        std::cout << "邮件发送成功！" << std::endl;
        std::cout << "收件人邮箱: " << recipientEmail << std::endl;
        std::cout << "主题: " << subject << std::endl;
        std::cout << "----------------------------------------" << std::endl;

        return true;
    }
    catch (const std::exception& e) {
        std::string errorMsg = "邮件发送异常: " + std::string(e.what());
        std::cerr << "[异常] " << errorMsg << std::endl;
        if (m_logManager) {
            m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", errorMsg.c_str(), e.what());
        }
        return false;
    }
}

// 辅助函数：将std::string转换为LPCTSTR
static LPCTSTR StringToLPCTSTR(const std::string& str)
{
    // 使用系统默认的ANSI代码页而不是UTF-8，以解决中文乱码问题
    int len = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
    wchar_t* buffer = new wchar_t[len];
    MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, buffer, len);
    return buffer;
}

bool SmtpManager::SendVerificationCode(const std::string& username, const std::string& email, std::string* errorMsg)
{
    try {
        // 调试信息：开始发送验证码
        LPCTSTR msg1 = StringToLPCTSTR("开始发送验证码给: " + email);
        MessageBox(NULL, msg1, _T("调试信息"), MB_OK | MB_ICONINFORMATION);
        delete[] msg1;

        // 清理过期的验证码
        CleanupExpiredCodes();
        MessageBox(NULL, _T("清理过期验证码完成"), _T("调试信息"), MB_OK | MB_ICONINFORMATION);

        // 检查是否在冷却期内
        if (IsInCooldown(email)) {
            long long currentTime = GetCurrentTimestamp();
            long long lastTime = m_lastSendTime[email];
            long long remainingSeconds = m_cooldownSeconds - (currentTime - lastTime);
            std::string errMsg = "发送过于频繁，请等待 " + std::to_string(remainingSeconds) + " 秒后再试";
            std::cerr << "[错误] " << errMsg << std::endl;
            LPCTSTR msg2 = StringToLPCTSTR(errMsg);
            MessageBox(NULL, msg2, _T("发送错误"), MB_OK | MB_ICONERROR);
            delete[] msg2;
            if (m_logManager)
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, username.c_str(), errMsg.c_str(), email.c_str());
            if (errorMsg)
                *errorMsg = errMsg;
            return false;
        }
        MessageBox(NULL, _T("不在冷却期内，可以发送"), _T("调试信息"), MB_OK | MB_ICONINFORMATION);

        // 生成验证码
        std::string code = GenerateVerificationCode();
        std::string codeInfo = "生成验证码: " + code + " 给用户: " + username;
        std::cout << codeInfo << std::endl;
        LPCTSTR msg3 = StringToLPCTSTR(codeInfo);
        MessageBox(NULL, msg3, _T("调试信息"), MB_OK | MB_ICONINFORMATION);
        delete[] msg3;

        // 存储验证码和时间戳 - 使用username作为键而不是email，以保持一致性
        StoreVerificationCode(username, code);
        MessageBox(NULL, _T("验证码存储成功"), _T("调试信息"), MB_OK | MB_ICONINFORMATION);

        // 调试SMTP服务器信息
        std::string smtpInfo = "SMTP服务器: " + m_smtpServer + ", 端口: " + std::to_string(m_smtpPort);
        LPCTSTR msg4 = StringToLPCTSTR(smtpInfo);
        MessageBox(NULL, msg4, _T("SMTP配置"), MB_OK | MB_ICONINFORMATION);
        delete[] msg4;

        // 发送连接测试
        std::cout << "\n[连接测试] 开始测试SMTP服务器连接..." << std::endl;
        MessageBox(NULL, _T("开始测试SMTP服务器连接"), _T("调试信息"), MB_OK | MB_ICONINFORMATION);
        std::string connectErrorMsg;
        bool connectSuccess = this->ConnectToSmtpServer(&connectErrorMsg);
        if (!connectSuccess) {
            std::string errMsg = "SMTP服务器连接测试失败: " + connectErrorMsg;
            std::cerr << "[错误] " << errMsg << std::endl;
            LPCTSTR msg5 = StringToLPCTSTR(errMsg);
            MessageBox(NULL, msg5, _T("连接错误"), MB_OK | MB_ICONERROR);
            delete[] msg5;
            if (m_logManager)
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, username.c_str(), errMsg.c_str(), email.c_str());
            if (errorMsg)
                *errorMsg = errMsg;
            return false;
        }
        MessageBox(NULL, _T("SMTP服务器连接成功!"), _T("调试信息"), MB_OK | MB_ICONINFORMATION);

        // 准备邮件内容 - 确保使用UTF-8编码
        std::string subject = "您的验证码";

        // 确保邮件正文内容正确构造，使用标准换行符
        std::string body;
        body += "尊敬的 ";
        body += username;
        body += ",\r\n\r\n";
        body += "您的验证码是: ";
        body += code;
        body += "\r\n";
        body += "请在5分钟内使用此验证码完成操作。\r\n\r\n";
        body += "此邮件请勿回复。";
        // 添加调试信息，确认邮件内容
        std::cout << "[调试] 邮件主题: " << subject << std::endl;
        std::cout << "[调试] 邮件正文: " << body << std::endl;
        MessageBox(NULL, _T("邮件内容准备完成"), _T("调试信息"), MB_OK | MB_ICONINFORMATION);

        // 发送邮件
        std::string emailErrorMsg;
        bool success = this->SendSmtpEmail(email, subject, body, &emailErrorMsg);
        if (success) {
            // 更新发送时间
            UpdateLastSendTime(email);
            MessageBox(NULL, _T("验证码发送成功!"), _T("成功"), MB_OK | MB_ICONINFORMATION);
            if (m_logManager)
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, username.c_str(), "验证码发送成功", email.c_str());
        }
        else {
            std::string errMsg = "验证码发送失败: " + emailErrorMsg;
            std::cerr << "[错误] " << errMsg << std::endl;
            LPCTSTR msg6 = StringToLPCTSTR(errMsg);
            MessageBox(NULL, msg6, _T("发送错误"), MB_OK | MB_ICONERROR);
            delete[] msg6;
            if (m_logManager)
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, username.c_str(), errMsg.c_str(), email.c_str());
            if (errorMsg)
                *errorMsg = errMsg;
        }

        return success;
    }
    catch (const std::exception& e) {
        std::string errMsg = "发送验证码异常: " + std::string(e.what());
        std::cerr << "[错误] " << errMsg << std::endl;
        LPCTSTR msg7 = StringToLPCTSTR(errMsg);
        MessageBox(NULL, msg7, _T("异常错误"), MB_OK | MB_ICONERROR);
        delete[] msg7;
        if (m_logManager)
            m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, username.c_str(), errMsg.c_str(), "exception");
        if (errorMsg)
            *errorMsg = errMsg;
        return false;
    }
}

bool SmtpManager::VerifyCode(const std::string& username, const std::string& code)
{
    try {
        // 检查验证码是否存在
        auto it = m_verificationCodes.find(username);
        if (it == m_verificationCodes.end()) {
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", "验证码不存在", username.c_str());
            }
            return false;
        }

        VerificationInfo& info = it->second;

        // 增加尝试次数
        info.attemptCount++;

        // 检查是否过期
        if (IsCodeExpired(username)) {
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", "验证码已过期", username.c_str());
            }
            m_verificationCodes.erase(it);
            return false;
        }

        // 检查尝试次数
        if (IsAttemptLimitExceeded(username)) {
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", "验证码尝试次数过多", username.c_str());
            }
            return false;
        }

        // 检查验证码是否已使用
        if (info.isUsed) {
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", "验证码已被使用", username.c_str());
            }
            return false;
        }

        // 验证验证码
        if (info.code == code) {
            // 验证成功，标记为已使用
            info.isUsed = true;

            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, username.c_str(), "验证码验证成功", "127.0.0.1");
            }

            return true;
        }
        else {
            if (m_logManager) {
                m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, username.c_str(), "验证码验证失败，错误的验证码", "127.0.0.1");
            }
            return false;
        }
    }
    catch (const std::exception& e) {
        if (m_logManager) {
            m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", "验证码验证异常", e.what());
        }
        return false;
    }
}

bool SmtpManager::IsCodeExpired(const std::string& username)
{
    auto it = m_verificationCodes.find(username);
    if (it == m_verificationCodes.end()) {
        return true; // 不存在的验证码视为已过期
    }

    long long currentTime = GetCurrentTimestamp();
    return it->second.expiryTime < currentTime;
}

bool SmtpManager::IsAttemptLimitExceeded(const std::string& username)
{
    auto it = m_verificationCodes.find(username);
    if (it == m_verificationCodes.end()) {
        return false; // 不存在的记录不限制
    }

    return it->second.attemptCount >= SmtpManager::MAX_VERIFICATION_ATTEMPTS;
}

void SmtpManager::ResetUserCode(const std::string& username)
{
    m_verificationCodes.erase(username);

    if (m_logManager) {
        m_logManager->AddLogEntry(LogType::ADMIN_ACCESS, "system", "重置用户验证码", username.c_str());
    }
}

int SmtpManager::GetRemainingTime(const std::string& username)
{
    auto it = m_verificationCodes.find(username);
    if (it == m_verificationCodes.end()) {
        return 0;
    }

    long long currentTime = GetCurrentTimestamp();
    long long remaining = it->second.expiryTime - currentTime;

    return remaining > 0 ? static_cast<int>(remaining) : 0;
}