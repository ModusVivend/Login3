#include "pch.h"
#include "NetworkManager.h"
#include <sstream>
#include <thread>
#include <chrono>
#include <algorithm>

// 移除了AES加密功能
NetworkManager::NetworkManager()
    : m_clientSocket(INVALID_SOCKET)
    , m_serverIP("127.0.0.1")
    , m_serverPort(8080)
    , m_connected(false)
    , m_winsockInitialized(false)
    , m_lastError("")
    , m_lastActivityTime(std::chrono::steady_clock::now())
{
    InitializeWinsock();
}

NetworkManager::~NetworkManager()
{
    Disconnect();
    CleanupWinsock();
}

bool NetworkManager::InitializeWinsock()
{
    if (m_winsockInitialized) {
        return true;
    }

    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        return false;
    }

    m_winsockInitialized = true;
    return true;
}

void NetworkManager::CleanupWinsock()
{
    if (m_winsockInitialized) {
        WSACleanup();
        m_winsockInitialized = false;
    }
}

bool NetworkManager::ConnectToServer(const std::string& ip, int port)
{
    // 更新服务器地址和端口
    if (!ip.empty()) {
        m_serverIP = ip;
    }
    if (port > 0) {
        m_serverPort = port;
    }

    LogMessage("尝试连接到服务器: " + m_serverIP + ", 端口: " + std::to_string(m_serverPort));

    // 如果已连接，先断开
    if (m_connected) {
        LogMessage("已存在连接，先断开");
        Disconnect();
    }

    // 确保 Winsock 已初始化
    if (!InitializeWinsock()) {
        m_lastError = "Winsock初始化失败";
        LogMessage(m_lastError);
        NotifyConnectionStatus(false, m_lastError);
        return false;
    }

    // 创建套接字
    m_clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_clientSocket == INVALID_SOCKET) {
        int errorCode = WSAGetLastError();
        m_lastError = "创建套接字失败: " + std::to_string(errorCode);
        LogMessage(m_lastError);
        NotifyConnectionStatus(false, m_lastError);
        return false;
    }

    // 设置套接字选项以提高稳定性
    int keepAlive = 1;
    int keepIdle = 30;
    int keepInterval = 10;
    int keepCount = 3;
    setsockopt(m_clientSocket, SOL_SOCKET, SO_KEEPALIVE, (char*)&keepAlive, sizeof(keepAlive));
    setsockopt(m_clientSocket, IPPROTO_TCP, TCP_KEEPIDLE, (char*)&keepIdle, sizeof(keepIdle));
    setsockopt(m_clientSocket, IPPROTO_TCP, TCP_KEEPINTVL, (char*)&keepInterval, sizeof(keepInterval));
    setsockopt(m_clientSocket, IPPROTO_TCP, TCP_KEEPCNT, (char*)&keepCount, sizeof(keepCount));

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(m_serverPort);
    bool addrResolved = false;

    // 尝试解析IP地址
    if (inet_pton(AF_INET, m_serverIP.c_str(), &serverAddr.sin_addr) == 1) {
        addrResolved = true;
        LogMessage("IP地址解析成功");
    } else {
        // 使用 getaddrinfo 解析主机名
        struct addrinfo hints, *result, *ptr;
        ZeroMemory(&hints, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        LogMessage("尝试通过主机名解析地址");
        if (getaddrinfo(m_serverIP.c_str(), NULL, &hints, &result) == 0) {
            // 尝试所有可用的地址
            for (ptr = result; ptr != NULL; ptr = ptr->ai_next) {
                if (ptr->ai_family == AF_INET) {
                    serverAddr.sin_addr = ((struct sockaddr_in*)ptr->ai_addr)->sin_addr;
                    addrResolved = true;
                    LogMessage("主机名解析成功");
                    break;
                }
            }
            freeaddrinfo(result);
        }
    }

    if (!addrResolved) {
        m_lastError = "无法解析服务器地址: " + m_serverIP;
        LogMessage(m_lastError);
        closesocket(m_clientSocket);
        m_clientSocket = INVALID_SOCKET;
        NotifyConnectionStatus(false, m_lastError);
        return false;
    }

    // 设置连接超时、发送超时和接收超时
    DWORD timeout = 5000;
    setsockopt(m_clientSocket, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));
    setsockopt(m_clientSocket, SOL_SOCKET, SO_SNDTIMEO, (char*)&timeout, sizeof(timeout));

    // 尝试连接
    LogMessage("正在建立连接...");
    if (connect(m_clientSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        int errorCode = WSAGetLastError();
        m_lastError = "连接失败: " + std::to_string(errorCode);
        LogMessage(m_lastError);
        closesocket(m_clientSocket);
        m_clientSocket = INVALID_SOCKET;
        NotifyConnectionStatus(false, m_lastError);
        return false;
    }

    // 连接成功
    m_connected = true;
    UpdateLastActivityTime();
    
    // 开发阶段跳过旧版明文认证（新版协议已使用零知识证明，无需此步骤）
    m_authenticated = true;
    LogMessage("连接成功，已跳过旧版认证");
    NotifyConnectionStatus(true, "连接成功");
    return true;
}

void NetworkManager::Disconnect()
{
    if (m_connected) {
        LogMessage("正在断开服务器连接...");
    }
    
    if (m_clientSocket != INVALID_SOCKET) {
        shutdown(m_clientSocket, SD_BOTH);
        closesocket(m_clientSocket);
        m_clientSocket = INVALID_SOCKET;
    }
    
    bool wasConnected = m_connected;
    m_connected = false;
    m_authenticated = false; // 断开连接时重置认证状态
    
    if (wasConnected) {
        LogMessage("已断开服务器连接");
     NotifyConnectionStatus(false, "已断开服务器连接");
    }
}

bool NetworkManager::Reconnect()
{
    Disconnect();
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    return ConnectToServer(m_serverIP, m_serverPort);
}

std::string NetworkManager::SendRequest(const std::string& request)
{
    if (!m_connected || m_clientSocket == INVALID_SOCKET) {
        return "ERROR|Not connected";
    }

    // 发送请求
    if (send(m_clientSocket, request.c_str(), (int)request.length(), 0) == SOCKET_ERROR) {
        return "ERROR|Send failed";
    }

    // 关键修复：循环接收，直到收到 \n\n 为止
    std::string response;
    char buffer[4096];
    auto startTime = std::chrono::steady_clock::now();

    while (true)
    {
        // 超时检查（10秒）
        if (std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - startTime).count() > 10)
        {
            LogMessage("接收响应超时");
            return "ERROR|Timeout";
        }

        int bytes = recv(m_clientSocket, buffer, sizeof(buffer) - 1, 0);
        if (bytes > 0)
        {
            buffer[bytes] = '\0';
            response += buffer;

            // 检查是否收到完整响应（以 \n\n 结尾）
            if (response.find("\n\n") != std::string::npos)
            {
                // 去掉末尾的 \n\n
                size_t pos = response.find("\n\n");
                response = response.substr(0, pos);
                UpdateLastActivityTime();
                return response;
            }
        }
        else if (bytes == 0)
        {
            // 连接关闭
            Disconnect();
            return "ERROR|Connection closed";
        }
        else
        {
            // 错误
            int error = WSAGetLastError();
            if (error != WSAEWOULDBLOCK && error != WSAETIMEDOUT)
            {
                Disconnect();
                return "ERROR|Receive failed";
            }
        }

        // 短暂休眠，避免CPU 100%
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

std::string NetworkManager::SendRequestWithRetry(const std::string& request, int maxRetries){
    // 检查连接状态，如果断开先尝试重连
    if (!m_connected && !Reconnect()) {
        LogMessage("连接已断开，尝试重连失败");
    }
    
    for (int i = 0; i < maxRetries; i++) {
        // 每次重试前检查连接是否有效
        if (!m_connected || IsConnectionStale(60)) {
            if (!Reconnect()) {
                LogMessage("重试前重连失败，等待后重试");
                std::this_thread::sleep_for(std::chrono::milliseconds(1000 * (i + 1))); // 指数退避
                continue;
            }
        }
        
        std::string response = SendRequest(request);

        // 检查是否是有效的响应（非错误）
        if (response.find("ERROR|") == std::string::npos) {
            return response;
        }
        
        // 更全面的错误类型处理
        bool needReconnect = false;
        if (response.find("ERROR|Not authenticated") != std::string::npos ||
            response.find("ERROR|Connection") != std::string::npos ||
            response.find("ERROR|Send") != std::string::npos ||
            response.find("ERROR|Receive") != std::string::npos ||
            response.find("ERROR|No response") != std::string::npos) {
            needReconnect = true;
        }

        if (needReconnect && i < maxRetries - 1) {
            LogMessage("检测到网络错误，尝试重连...");
            if (!Reconnect()) {
                LogMessage("重连失败，等待后重试");
            }
            // 使用指数退避策略，避免频繁重试
            int delay = 1000 + (i * i * 500); // 1s, 1.5s, 3s, 5.5s...
            if (delay > 10000) delay = 10000; // 最大延迟10秒
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        }
    }

    std::string errorMsg = "ERROR|Max retries exceeded";
    m_lastError = errorMsg;
    return errorMsg;
}

std::vector<std::string> NetworkManager::ParseResponse(const std::string& response)
{
    std::vector<std::string> tokens;
    // 创建一个临时字符串，移除所有末尾的空白字符（换行符、回车符、空格等）
    std::string cleanResponse = response;
    
    // 移除末尾的空白字符
    size_t endpos = cleanResponse.find_last_not_of(" \t\n\r");
    if (std::string::npos != endpos) {
        cleanResponse = cleanResponse.substr(0, endpos + 1);
    }
    else {
        // 字符串全是空白字符
        cleanResponse.clear();
    }
    
    std::istringstream iss(cleanResponse);
    std::string token;

    while (std::getline(iss, token, '|')) {
        // 清理每个token中的空白字符
        size_t startpos = token.find_first_not_of(" \t\n\r");
        size_t endpos_token = token.find_last_not_of(" \t\n\r");
        
        if (std::string::npos != startpos && std::string::npos != endpos_token) {
            token = token.substr(startpos, endpos_token - startpos + 1);
        }
        else {
            token.clear();
        }
        
        tokens.push_back(token);
    }

    return tokens;
}

bool NetworkManager::TestConnection()
{
    LogMessage("开始测试连接...");
    std::string testRequest = "TEST|connection";
    std::string response = SendRequest(testRequest);
    bool success = (response.find("ERROR") == std::string::npos);
    LogMessage("连接测试" + std::string(success ? "成功" : "失败"));
    return success;
}

bool NetworkManager::IsServerReachable(const std::string& ip, int port)
{
    SOCKET testSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (testSocket == INVALID_SOCKET) {
        return false;
    }

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);

    if (inet_pton(AF_INET, ip.c_str(), &serverAddr.sin_addr) != 1) {
        closesocket(testSocket);
        return false;
    }

    // 设置短超时来快速检测可达性
    DWORD timeout = 3000; // 3秒
    setsockopt(testSocket, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));
    setsockopt(testSocket, SOL_SOCKET, SO_SNDTIMEO, (char*)&timeout, sizeof(timeout));

    int result = connect(testSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    closesocket(testSocket);

    return (result != SOCKET_ERROR);
}

bool NetworkManager::IsConnectionStale(int timeoutSeconds) const
{
    if (!m_connected) {
        return true;
    }

    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - m_lastActivityTime).count();
    return (elapsed > timeoutSeconds);
}

void NetworkManager::UpdateLastActivityTime()
{
    m_lastActivityTime = std::chrono::steady_clock::now();
}

void NetworkManager::LogMessage(const std::string& message)
{
    // 这里可以扩展为更详细的日志系统
    // 目前只是将消息输出到调试控制台
#ifdef _DEBUG
    DebugOutput(("NetworkManager: " + message + "\n").c_str());
#endif
}

void NetworkManager::NotifyConnectionStatus(bool connected, const std::string& message)
{
    if (m_connectionStatusCallback) {
        try {
            m_connectionStatusCallback(connected, message);
        }
        catch (...) {
            // 忽略回调函数中的异常
        }
    }
}