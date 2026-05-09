#pragma once
#include <string>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <functional>
#include <chrono>


#pragma comment(lib, "ws2_32.lib")

class NetworkManager
{
private:
    bool m_authenticated = false;
    SOCKET m_clientSocket;
    std::string m_serverIP;
    int m_serverPort;
    bool m_connected;
    bool m_winsockInitialized;
    std::string m_lastError;
    std::chrono::steady_clock::time_point m_lastActivityTime;

public:
    NetworkManager();
    ~NetworkManager();

    // 连接管理
    bool ConnectToServer(const std::string& ip = "127.0.0.1", int port = 8080);
    void Disconnect();
    bool IsConnected() const { return m_connected; }
    bool Reconnect();

    // 服务器设置
    void SetServerAddress(const std::string& ip, int port) {
        m_serverIP = ip;
        m_serverPort = port;
    }
    std::string GetServerIP() const { return m_serverIP; }
    int GetServerPort() const { return m_serverPort; }

    // 通信方法
    std::string SendRequest(const std::string& request);
    std::string SendRequestWithRetry(const std::string& request, int maxRetries = 3);

    // 响应解析
    static std::vector<std::string> ParseResponse(const std::string& response);

    // 连接测试
    bool TestConnection();
    bool IsServerReachable(const std::string& ip, int port);

    // 错误和状态管理
    std::string GetLastError() const { return m_lastError; }
    void ClearError() { m_lastError.clear(); }
    std::chrono::steady_clock::time_point GetLastActivityTime() const { return m_lastActivityTime; }
    bool IsConnectionStale(int timeoutSeconds = 300) const;

    // 回调函数类型定义
    using ConnectionStatusCallback = std::function<void(bool connected, const std::string& message)>;
    using MessageCallback = std::function<void(const std::string& message, bool isSent)>;

    // 回调函数设置
    void SetConnectionStatusCallback(ConnectionStatusCallback callback) { m_connectionStatusCallback = callback; }
    void SetMessageCallback(MessageCallback callback) { m_messageCallback = callback; }

private:
    bool InitializeWinsock();
    void CleanupWinsock();
    void UpdateLastActivityTime();
    void LogMessage(const std::string& message);
    void NotifyConnectionStatus(bool connected, const std::string& message = "");

private:
    ConnectionStatusCallback m_connectionStatusCallback;
    MessageCallback m_messageCallback;
};