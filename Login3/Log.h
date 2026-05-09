#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <chrono>
#include <iomanip>
#include <ctime>

// 日志类型枚举
enum class LogType {
    LOGIN,              // 登录
    REGISTER,           // 注册
    FORGOT_PASSWORD,    // 忘记密码
    FORGOT_BY_PHONE,    // 通过手机找回
    ADMIN_ACCESS        // 管理员访问（增删改查操作）
};

// 日志条目结构
struct LogEntry {
    std::string timestamp;      // 时间戳
    LogType type;               // 日志类型
    std::string username;       // 用户名
    std::string details;        // 详细信息
    std::string ipAddress;      // IP地址，可选

    // 构造函数
    LogEntry() {}
    LogEntry(LogType t, const std::string& user, const std::string& detail, const std::string& ip = "")
        : type(t), username(user), details(detail), ipAddress(ip) {
        timestamp = getCurrentTimestamp();
    }

private:
    std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;

        std::ostringstream oss;
        
        // 使用localtime_s替代localtime以避免安全警告
        tm local_tm;
        localtime_s(&local_tm, &time_t);
        oss << std::put_time(&local_tm, "%Y-%m-%d %H:%M:%S");
        oss << '.' << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
};

// 日志管理器类
class LogManager {
private:
    std::string logFileName;
    std::vector<LogEntry> logs;

public:
    // 默认构造函数
    LogManager();
    // 带参数构造函数
    LogManager(const std::string& filename);

    // 添加日志条目
    void AddLogEntry(LogType type, const std::string& username, const std::string& details, const std::string& ipAddress = "");

    // 保存日志到文件
    bool SaveLogsToFile();

    // 从文件加载日志
    bool LoadLogsFromFile();

    // 获取所有日志条目
    const std::vector<LogEntry>& GetLogs() const;

    // 根据类型过滤日志
    std::vector<LogEntry> GetLogsByType(LogType type);

    // 根据用户名过滤日志
    std::vector<LogEntry> GetLogsByUsername(const std::string& username);

    // 清除日志
    void ClearLogs();

    // 获取日志类型的字符串表示
    std::string GetLogTypeString(LogType type);
};