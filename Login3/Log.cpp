#include "pch.h"
#include "Log.h"
#include <algorithm>
#include <iostream>

// 默认构造函数
LogManager::LogManager() : logFileName("audit_logs.dat") {
    try {
        LoadLogsFromFile();
    } catch (const std::exception& e) {
        std::cerr << "[异常] 加载日志文件失败: " << e.what() << std::endl;
    }
}

// 带参数构造函数
LogManager::LogManager(const std::string& filename) : logFileName(filename) {
    try {
        LoadLogsFromFile();
    } catch (const std::exception& e) {
        std::cerr << "[异常] 加载日志文件失败: " << e.what() << std::endl;
    }
}

// 添加日志条目
void LogManager::AddLogEntry(LogType type, const std::string& username, const std::string& details, const std::string& ipAddress) {
    LogEntry entry(type, username, details, ipAddress);
    logs.push_back(entry);
    SaveLogsToFile();  // 立即保存到文件
}

// 保存日志到文件
bool LogManager::SaveLogsToFile() {
    std::ofstream file(logFileName, std::ios::out | std::ios::trunc);
    if (!file.is_open()) {
        return false;
    }

    for (const auto& log : logs) {
        file << log.timestamp << "|"
            << static_cast<int>(log.type) << "|"
            << log.username << "|"
            << log.details << "|"
            << log.ipAddress << "\n";
    }

    file.close();
    return true;
}

// 从文件加载日志
bool LogManager::LoadLogsFromFile() {
    logs.clear();
    std::ifstream file(logFileName);
    if (!file.is_open()) {
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string token;
        LogEntry entry;

        // 解析时间戳
        if (std::getline(iss, token, '|')) {
            entry.timestamp = token;
        }

        // 解析日志类型
        if (std::getline(iss, token, '|')) {
            try {
                int typeValue = std::stoi(token);
                // 验证日志类型值是否在有效范围内
                if (typeValue >= 0 && typeValue <= static_cast<int>(LogType::ADMIN_ACCESS)) {
                    entry.type = static_cast<LogType>(typeValue);
                } else {
                    // 无效的日志类型，使用默认值
                    entry.type = LogType::LOGIN;
                    std::cerr << "[警告] 无效的日志类型值: " << typeValue << ", 使用默认类型" << std::endl;
                }
            } catch (const std::invalid_argument&) {
                // 无法转换为整数，使用默认值
                entry.type = LogType::LOGIN;
                std::cerr << "[警告] 日志类型字段不是有效整数: " << token << ", 使用默认类型" << std::endl;
            } catch (const std::out_of_range&) {
                // 值超出范围，使用默认值
                entry.type = LogType::LOGIN;
                std::cerr << "[警告] 日志类型值超出范围: " << token << ", 使用默认类型" << std::endl;
            }
        } else {
            // 没有日志类型字段，使用默认值
            entry.type = LogType::LOGIN;
        }

        // 解析用户名
        if (std::getline(iss, token, '|')) {
            entry.username = token;
        }

        // 解析详细信息
        if (std::getline(iss, token, '|')) {
            entry.details = token;
        }

        // 解析IP地址
        if (std::getline(iss, token, '|')) {
            entry.ipAddress = token;
        }

        logs.push_back(entry);
    }

    file.close();
    return true;
}

// 获取所有日志条目
const std::vector<LogEntry>& LogManager::GetLogs() const {
    return logs;
}

// 根据日志类型过滤日志
std::vector<LogEntry> LogManager::GetLogsByType(LogType type) {
    std::vector<LogEntry> filteredLogs;
    std::copy_if(logs.begin(), logs.end(), std::back_inserter(filteredLogs),
        [type](const LogEntry& entry) {
            return entry.type == type;
        });
    return filteredLogs;
}

// 根据用户名过滤日志
std::vector<LogEntry> LogManager::GetLogsByUsername(const std::string& username) {
    std::vector<LogEntry> filteredLogs;
    std::copy_if(logs.begin(), logs.end(), std::back_inserter(filteredLogs),
        [username](const LogEntry& entry) {
            return entry.username == username;
        });
    return filteredLogs;
}

// 清空日志
void LogManager::ClearLogs() {
    logs.clear();
    SaveLogsToFile();
}

// 获取日志类型字符串表示
// ȡ־ַʾ
std::string LogManager::GetLogTypeString(LogType type) {
    switch (type) {
    case LogType::LOGIN:
        return "登录";
    case LogType::REGISTER:
        return "注册";
    case LogType::FORGOT_PASSWORD:
        return "忘记密码";
    case LogType::FORGOT_BY_PHONE:
        return "通过手机找回";
    case LogType::ADMIN_ACCESS:
        return "管理员访问";
    default:
        return "未知";
    }
}