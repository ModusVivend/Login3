#include "pch.h"
#include "User.h"
#include "Log.h"
#include "Login3.h"
#include <algorithm>
#include <random>
#include <ctime>
#include <time.h>
#include <iostream>


// 初始化COM库;
struct COMInitializer {
    COMInitializer() {
        CoInitialize(NULL);
    }
    ~COMInitializer() {
        CoUninitialize();
    }
};
static COMInitializer comInitializer;

UserManager::UserManager(const std::string& filename)
    : dataFileName(filename), logManager(nullptr), m_bConnected(false), m_useNetwork(true)
    , m_otpManager(nullptr), m_securityQuestionsFileName("security_questions.dat")
{
    // 初始化网络管理器
    m_networkManager.SetServerAddress("127.0.0.1", 8080);
    
    // 设置网络状态回调
    m_networkManager.SetConnectionStatusCallback([this](bool connected, const std::string& message) {
        if (logManager) {
            LogType logType = connected ? LogType::LOGIN : LogType::LOGIN; // 替换不存在的SECURITY为LOGIN
            logManager->AddLogEntry(logType, "NetworkManager", "网络连接状态: " + message, "127.0.0.1");
        }
    });
    
    // 设置消息回调
    m_networkManager.SetMessageCallback([this](const std::string& message, bool isSent) {
        if (logManager && isSent) {
            logManager->AddLogEntry(LogType::LOGIN, "NetworkManager", "发送网络请求: " + message, "127.0.0.1"); // 替换不存在的INFO为LOGIN
        }
    });

    // 尝试连接服务器
    if (!m_networkManager.ConnectToServer()) {
        // 连接失败，记录日志但不影响程序运行
        // 注意：这里logManager可能尚未设置，因此需要检查
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, "system", "服务器连接失败，使用本地模式", "127.0.0.1");
        }
    }

    // 初始化数据库连接
    InitializeDatabaseConnection();

    // 尝试连接到数据库
    if (ConnectToDatabase()) {
        // 从数据库加载用户数据
        LoadUsersFromDatabase();
    }

    // 仅加载现有用户，不自动补默认管理员或审计员
}

UserManager::UserManager()
    : dataFileName("users.dat"), logManager(nullptr), m_bConnected(false), m_useNetwork(true)
    , m_otpManager(nullptr), m_securityQuestionsFileName("security_questions.dat")
{
    // 初始化网络管理器
    m_networkManager.SetServerAddress("127.0.0.1", 8080);
    
    // 设置网络状态回调
    m_networkManager.SetConnectionStatusCallback([this](bool connected, const std::string& message) {
        if (logManager) {
            LogType logType = connected ? LogType::LOGIN : LogType::LOGIN; // 替换不存在的SECURITY为LOGIN
            logManager->AddLogEntry(logType, "NetworkManager", "网络连接状态: " + message, "127.0.0.1");
        }
    });
    
    // 设置消息回调
    m_networkManager.SetMessageCallback([this](const std::string& message, bool isSent) {
        if (logManager && isSent) {
            logManager->AddLogEntry(LogType::LOGIN, "NetworkManager", "发送网络请求: " + message, "127.0.0.1"); // 替换不存在的INFO为LOGIN
        }
    });

    // 尝试连接服务器
    if (!m_networkManager.ConnectToServer()) {
        // 连接失败，记录日志但不影响程序运行
        // 注意：这里logManager可能尚未设置，因此需要检查
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, "system", "服务器连接失败，使用本地模式", "127.0.0.1");
        }
    }

    // 初始化数据库连接
    InitializeDatabaseConnection();

    // 尝试连接到数据库
    if (!ConnectToDatabase()) {
        // 如果无法连接到数据库，回退到文件存储
        LoadUsersFromDatabase();
    }
    else {
        // 从数据库加载用户数据
        LoadUsersFromDatabase();
    }

    bool needSave = false;



    // 如果添加了默认用户，则保存到数据库
    if (needSave) {
        SaveUsersToDatabase();
    }
}

bool UserManager::InitializeDatabaseConnection() {
    try {
        m_pConnection.CreateInstance(__uuidof(Connection));
        return true;
    }
    catch (_com_error&) {
        // 记录错误日志
        return false;
    }
}

bool UserManager::ConnectToDatabase() {
    try {
        _bstr_t connectionString = "Provider=SQLOLEDB;Data Source=DESKTOP-2M1J7JB\\HOS;Initial Catalog=master;Integrated Security=SSPI;";

        m_pConnection->Open(connectionString, "", "", adModeUnknown);
        m_bConnected = true;

        // 创建数据库和表（如果不存在）
        try {
            // 1. 创建数据库
            _CommandPtr pCommand = m_pConnection->Execute(
                "IF NOT EXISTS (SELECT name FROM sys.databases WHERE name = 'LoginDB') CREATE DATABASE LoginDB",
                NULL, adCmdText);

            // 2. 切换到 LoginDB 数据库
            pCommand = m_pConnection->Execute("USE LoginDB", NULL, adCmdText);

            // 3. 创建用户表
            _bstr_t createUserTableSQL =
                "IF NOT EXISTS (SELECT * FROM sysobjects WHERE name='Users' AND xtype='U') "
                "CREATE TABLE Users ("
                "Username NVARCHAR(50) PRIMARY KEY, "
                "Password NVARCHAR(255), "
                "Email NVARCHAR(100), "
                "Phone NVARCHAR(20), "
                "UserType INT, "
                "FailedLoginAttempts INT, "
                "LockStartTime NVARCHAR(50), "
                "LockoutEndTime NVARCHAR(50), "
                "ApprovalStatus INT, "
                "PasswordChallengeN INT DEFAULT 1000, "  // 添加挑战值字段
                "PasswordChallengeR NVARCHAR(32)"        // 添加随机值字段
                ")";
            pCommand = m_pConnection->Execute(createUserTableSQL, NULL, adCmdText);

            // 4. 创建日志表
            _bstr_t createLogTableSQL =
                "IF NOT EXISTS (SELECT * FROM sysobjects WHERE name='AuditLogs' AND xtype='U') "
                "CREATE TABLE AuditLogs ("
                "Id INT IDENTITY(1,1) PRIMARY KEY, "
                "Timestamp DATETIME, "
                "LogType INT, "
                "Username NVARCHAR(50), "
                "Details NVARCHAR(500), "
                "IpAddress NVARCHAR(50)"
                ")";
            pCommand = m_pConnection->Execute(createLogTableSQL, NULL, adCmdText);

        }
        catch (_com_error& e) {
            // 表可能已存在，忽略这个错误
#ifdef _DEBUG
            DebugOutput("数据库表已存在或创建失败，继续执行...");
#endif
        }

        return true;
    }
    catch (_com_error& e) {
        m_bConnected = false;
        return false;
    }
}

void UserManager::DisconnectFromDatabase() {
    if (m_pConnection && m_bConnected) {
        try {
            m_pConnection->Close();
            m_bConnected = false;
        }
        catch (_com_error&) {
            // 忽略关闭连接时的错误
        }
    }
}

bool UserManager::SaveUsersToDatabase() {
    if (!m_bConnected || !m_pConnection) {
        return false;
    }

    try {
        // 开始事务
        m_pConnection->BeginTrans();

        // 清空现有数据
        _CommandPtr pCommand = m_pConnection->Execute("DELETE FROM Users", NULL, adCmdText);

        // 插入所有用户数据
        for (const auto& user : users) {
            std::string sqlStr = "INSERT INTO Users (Username, Password, Email, Phone, UserType, FailedLoginAttempts, LockStartTime, LockoutEndTime, ApprovalStatus, PasswordChallengeN, PasswordChallengeR) VALUES ('" +
                user.username + "', '" +
                user.password + "', '" +
                user.email + "', '" +
                user.phone + "', " +
                std::to_string(static_cast<int>(user.userType)) + ", " +
                std::to_string(user.failedLoginAttempts) + ", " +
                "'" + user.lockoutStartTime + "'" + ", " +
                "'" + user.lockoutEndTime + "'" + ", " +
                std::to_string(static_cast<int>(user.approvalStatus)) + ", " +
                std::to_string(user.challengeN) + ", '" +
                user.challengeR + "')";

            _bstr_t insertSQL(sqlStr.c_str());
            pCommand = m_pConnection->Execute(insertSQL, NULL, adCmdText);
        }

        // 提交事务
        m_pConnection->CommitTrans();
        return true;
    }
    catch (_com_error&) {
        // 回滚事务
        try {
            m_pConnection->RollbackTrans();
        } catch (...) {
            // 忽略回滚错误
        }
        return false;
    }
}

bool UserManager::LoadUsersFromDatabase() {
    if (!m_bConnected || !m_pConnection) {
        return false;
    }

    try {
        users.clear();

        _CommandPtr pCommand;
        pCommand.CreateInstance(__uuidof(Command));
        pCommand->ActiveConnection = m_pConnection;
        pCommand->CommandText = "SELECT Username, Password, Email, Phone, UserType, FailedLoginAttempts, LockStartTime, LockoutEndTime, ApprovalStatus, PasswordChallengeN, PasswordChallengeR FROM Users";
        pCommand->CommandType = adCmdText;

        _RecordsetPtr pRecordset = pCommand->Execute(NULL, NULL, adCmdText);

        while (!pRecordset->EndOfFile) {
            UserInfo user;
            _bstr_t bstrUsername = pRecordset->Fields->GetItem("Username")->Value;
            user.username = WideToUtf8(bstrUsername);

            _bstr_t bstrPassword = pRecordset->Fields->GetItem("Password")->Value;
            user.password = WideToUtf8(bstrPassword);

            _bstr_t bstrEmail = pRecordset->Fields->GetItem("Email")->Value;
            user.email = WideToUtf8(bstrEmail);

            _bstr_t bstrPhone = pRecordset->Fields->GetItem("Phone")->Value;
            user.phone = WideToUtf8(bstrPhone);

            user.userType = static_cast<UserType>((long)pRecordset->Fields->GetItem("UserType")->Value);
            user.failedLoginAttempts = (long)pRecordset->Fields->GetItem("FailedLoginAttempts")->Value;
            
            // 加载锁定开始时间
            VARIANT varStartTime = pRecordset->Fields->GetItem("LockStartTime")->Value;
            if (varStartTime.vt != VT_NULL) {
                _bstr_t bstrStartTime(varStartTime);
                user.lockoutStartTime = WideToUtf8(bstrStartTime);
            } else {
                user.lockoutStartTime = "";
            }
            
            // 加载锁定结束时间
            VARIANT varEndTime = pRecordset->Fields->GetItem("LockoutEndTime")->Value;
            if (varEndTime.vt != VT_NULL) {
                _bstr_t bstrEndTime(varEndTime);
                user.lockoutEndTime = WideToUtf8(bstrEndTime);
            } else {
                user.lockoutEndTime = "";
            }
            user.approvalStatus = static_cast<UserApprovalStatus>((long)pRecordset->Fields->GetItem("ApprovalStatus")->Value);
            
            // 加载密码挑战值
            try {
                user.challengeN = (long)pRecordset->Fields->GetItem("PasswordChallengeN")->Value;
                
                VARIANT varR = pRecordset->Fields->GetItem("PasswordChallengeR")->Value;
                if (varR.vt != VT_NULL) {
                    _bstr_t bstrR(varR);
                    user.challengeR = WideToUtf8(bstrR);
                } else {
                    user.challengeR = "";
                }
            } catch (...) {
                // 兼容旧数据库，没有这些字段时使用默认值
                user.challengeN = 1000;
                // 生成随机字符串
                static const char chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
                std::string result;
                std::random_device rd;
                std::mt19937 gen(rd());
                std::uniform_int_distribution<> dis(0, sizeof(chars) - 2);
                for (int i = 0; i < 32; ++i) {
                    result += chars[dis(gen)];
                }
                user.challengeR = result;
            }
            
            // 🔧 所有用户(包括管理员)都使用挑战响应机制
            user.useMultipleHash = true;

            users.push_back(user);
            pRecordset->MoveNext();
        }

        return true;
    }
    catch (_com_error&) {
        return false;
    }
}

/// <summary>
/// 新增：通过网络命令从服务器获取用户列表（MongoDB优先）
/// </summary>
bool UserManager::LoadUsersFromNetwork(const std::string& requestUser) {
    if (!m_useNetwork || !m_networkManager.IsConnected()) {
        return false;
    }

    try {
        // 发送GET_ALL_USERS命令
        std::string request = "GET_ALL_USERS|" + requestUser + "\n\n";
        std::string response = m_networkManager.SendRequestWithRetry(request);

        std::vector<std::string> tokens = NetworkManager::ParseResponse(response);
        if (tokens.size() < 2 || tokens[0] != "SUCCESS") {
            DebugOutput("[网络获取用户列表] 失败\n");
            return false;
        }

        int userCount = std::stoi(tokens[1]);
        users.clear();

        // 解析用户数据：USERNAME|EMAIL|PHONE|USERTYPE|APPROVALSTATUS|FAILEDATTEMPTS
        for (int i = 0; i < userCount; i++) {
            int baseIndex = 2 + i * 6;
            if (baseIndex + 5 >= tokens.size()) break;

            UserInfo user;
            user.username = tokens[baseIndex];
            user.email = tokens[baseIndex + 1];
            user.phone = tokens[baseIndex + 2];
            user.userType = static_cast<UserType>(std::stoi(tokens[baseIndex + 3]));
            user.approvalStatus = static_cast<UserApprovalStatus>(std::stoi(tokens[baseIndex + 4]));
            user.failedLoginAttempts = std::stoi(tokens[baseIndex + 5]);
            
            // 网络获取的用户不包含密码，设为空
            user.password = "";
            user.useMultipleHash = true;
            user.challengeN = 1000;
            user.challengeR = "";

            users.push_back(user);
        }

        CString debugMsg;
        debugMsg.Format(_T("[网络获取用户列表] 成功获取 %d 个用户\n"), userCount);
        OutputDebugString(debugMsg);
        return true;
    }
    catch (...) {
        DebugOutput("[网络获取用户列表] 异常\n");
        return false;
    }
}

/// <summary>
/// 新增：通过网络命令从服务器获取待审核用户列表（MongoDB优先）
/// </summary>
bool UserManager::LoadPendingUsersFromNetwork(const std::string& requestUser) {
    if (!m_useNetwork || !m_networkManager.IsConnected()) {
        return false;
    }

    try {
        // 发送GET_PENDING_USERS命令
        std::string request = "GET_PENDING_USERS|" + requestUser + "\n\n";
        std::string response = m_networkManager.SendRequestWithRetry(request);

        std::vector<std::string> tokens = NetworkManager::ParseResponse(response);
        if (tokens.size() < 2 || tokens[0] != "SUCCESS") {
            DebugOutput("[网络获取待审核用户] 失败\n");
            return false;
        }

        int userCount = std::stoi(tokens[1]);
        users.clear();  // 清空当前列表，只显示待审核用户

        // 解析用户数据
        for (int i = 0; i < userCount; i++) {
            int baseIndex = 2 + i * 6;
            if (baseIndex + 5 >= tokens.size()) break;

            UserInfo user;
            user.username = tokens[baseIndex];
            user.email = tokens[baseIndex + 1];
            user.phone = tokens[baseIndex + 2];
            user.userType = static_cast<UserType>(std::stoi(tokens[baseIndex + 3]));
            user.approvalStatus = static_cast<UserApprovalStatus>(std::stoi(tokens[baseIndex + 4]));
            user.failedLoginAttempts = std::stoi(tokens[baseIndex + 5]);
            
            user.password = "";
            user.useMultipleHash = true;
            user.challengeN = 1000;
            user.challengeR = "";

            users.push_back(user);
        }

        CString debugMsg;
        debugMsg.Format(_T("[网络获取待审核用户] 成功获取 %d 个用户\n"), userCount);
        OutputDebugString(debugMsg);
        return true;
    }
    catch (...) {
        DebugOutput("[网络获取待审核用户] 异常\n");
        return false;
    }
}

bool UserManager::SaveUsersToFile()
{
    std::ofstream file(dataFileName, std::ios::binary);
    if (!file.is_open()) return false;

    for (const auto& user : users)
    {
        file << user.username << std::endl;
        file << user.password << std::endl;
        file << user.email << std::endl;
        file << user.phone << std::endl;
        file << static_cast<int>(user.userType) << std::endl;
        file << user.failedLoginAttempts << std::endl;
        file << user.lockoutStartTime << std::endl;
        file << user.lockoutEndTime << std::endl;
        file << static_cast<int>(user.approvalStatus) << std::endl;

        // 新增：保存挑战值（即使是 0 和空字符串也要写）
        file << user.challengeN << std::endl;
        file << user.challengeR << std::endl;
    }

    file.close();
    return true;
}

// 密码重置时OTP验证相关方法实现
bool UserManager::SendOTPForForgotPassword(const std::string& username, const std::string& identifier, const std::string& otpType) {
    // 查找用户
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, "发送OTP失败：用户不存在", "127.0.0.1");
        }
        return false;
    }

    const UserInfo& user = users[userIndex];
    
    // 检查用户是否需要OTP验证
    if (otpType == "email") {
        if (user.email != identifier || user.email.empty()) {
            if (logManager) {
                logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, "发送邮箱OTP失败：邮箱不匹配或为空", "127.0.0.1");
            }
            return false;
        }
        
        if (!user.emailOTPVerified) {
            if (logManager) {
                logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, "发送邮箱OTP失败：邮箱未验证", "127.0.0.1");
            }
            return false;
        }
    }
    else if (otpType == "phone") {
        if (user.phone != identifier || user.phone.empty()) {
            if (logManager) {
                logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, "发送手机号OTP失败：手机号不匹配或为空", "127.0.0.1");
            }
            return false;
        }
        
        if (!user.phoneOTPVerified) {
            if (logManager) {
                logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, "发送手机号OTP失败：手机号未验证", "127.0.0.1");
            }
            return false;
        }
    }
    
    // 通过OTPProvider发送OTP
    bool success = false;
    if (otpType == "email") {
        success = g_otpProvider.SendOTP(identifier, "email", "forgot_password");
    }
    else if (otpType == "phone") {
        success = g_otpProvider.SendOTP(identifier, "phone", "forgot_password");
    }
    
    if (success) {
        if (logManager) {
            std::string logMessage = "发送" + std::string(otpType == "email" ? "邮箱" : "手机号") + "OTP成功";
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMessage, "127.0.0.1");
        }
        return true;
    }
    else {
        if (logManager) {
            std::string logMessage = "发送" + std::string(otpType == "email" ? "邮箱" : "手机号") + "OTP失败";
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMessage, "127.0.0.1");
        }
        return false;
    }
}

bool UserManager::VerifyOTPForForgotPassword(const std::string& username, const std::string& otp, const std::string& identifier, const std::string& otpType) {
    // 验证OTP
    bool verified = g_otpProvider.VerifyOTP(identifier, otp, otpType, "forgot_password");
    
    if (verified) {
        if (logManager) {
            std::string logMessage = std::string(otpType == "email" ? "邮箱" : "手机号") + "OTP验证成功";
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMessage, "127.0.0.1");
        }
        
        // 更新用户的OTP验证状态
        UpdateUserInfo(username, [&](UserInfo& userInfo) {
            if (otpType == "email") {
                userInfo.emailOTPVerified = true;
            }
            else if (otpType == "phone") {
                userInfo.phoneOTPVerified = true;
            }
        });
        
        return true;
    }
    else {
        if (logManager) {
            std::string logMessage = std::string(otpType == "email" ? "邮箱" : "手机号") + "OTP验证失败";
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMessage, "127.0.0.1");
        }
        return false;
    }
}

bool UserManager::IsForgotPasswordOTPRequired(const std::string& username) {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        return false; // 用户不存在
    }
    
    const UserInfo& user = users[userIndex];
    
    // 如果用户设置了邮箱或手机号OTP验证，且已验证过，则在重置密码时需要OTP验证
    bool emailOTPRequired = (!user.email.empty() && user.emailOTPVerified);
    bool phoneOTPRequired = (!user.phone.empty() && user.phoneOTPVerified);
    
    return emailOTPRequired || phoneOTPRequired;
}

bool UserManager::IsForgotPasswordEmailOTPRequired(const std::string& username) {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        return false;
    }
    
    const UserInfo& user = users[userIndex];
    
    // 如果用户设置了邮箱OTP验证，且已验证过，则在重置密码时需要邮箱OTP验证
    return (!user.email.empty() && user.emailOTPVerified);
}

bool UserManager::IsEmailOTPRequired(const std::string& username) const {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        return false;
    }

    const UserInfo& user = users[userIndex];
    
    // 检查用户是否设置了邮箱OTP验证
    // 对于安全管理员和审计管理员，强制要求邮箱OTP
    if (user.userType == UserType::SECURITY_ADMIN || user.userType == UserType::AUDIT_ADMIN) {
        return !user.email.empty();
    }
    
    // 对于普通用户，如果绑定了邮箱且已验证，则需要邮箱OTP
    return !user.email.empty() && user.emailOTPVerified;
}

bool UserManager::IsPhoneOTPRequired(const std::string& username) const {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        return false;
    }

    const UserInfo& user = users[userIndex];
    
    // 检查用户是否设置了手机号OTP验证
    // 对于安全管理员和审计管理员，强制要求手机号OTP
    if (user.userType == UserType::SECURITY_ADMIN || user.userType == UserType::AUDIT_ADMIN) {
        return !user.phone.empty();
    }
    
    // 对于普通用户，如果绑定了手机号且已验证，则需要手机号OTP
    return !user.phone.empty() && user.phoneOTPVerified;
}

bool UserManager::LoadUsersFromFile()
{
    std::ifstream file(dataFileName, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }

    users.clear();
    std::string line;

    while (std::getline(file, line)) {
        UserInfo user;
        user.username = line;
        if (!std::getline(file, line)) break;
        user.password = line;
        if (!std::getline(file, line)) break;
        user.email = line;
        if (!std::getline(file, line)) break;
        user.phone = line;
        if (!std::getline(file, line)) break;
        user.userType = static_cast<UserType>(std::stoi(line));
        if (!std::getline(file, line)) break;
        user.failedLoginAttempts = std::stoi(line);
        if (!std::getline(file, line)) break;
        user.lockoutStartTime = line;
        if (!std::getline(file, line)) break;
        user.lockoutEndTime = line;
        if (!std::getline(file, line)) break;
        user.approvalStatus = static_cast<UserApprovalStatus>(std::stoi(line));

        // ========== 关键修改：永远不信任本地文件的挑战值 ==========
        // 原因：数据库才是唯一可信源！
        // 即使本地文件有 challengeN/R，也强制清空，强制走网络获取
        user.challengeN = 0;        // 0 表示“未知”，必须走网络获取
        user.challengeR = "";       // 空字符串表示“未知”

        // 🔧 所有用户(包括管理员)都使用挑战响应机制
        user.useMultipleHash = true;

        users.push_back(user);
    }

    file.close();
    return true;
}

void UserManager::SetLogManager(LogManager* logManager) {
    this->logManager = logManager;
    // 同时设置SMTP管理器的日志管理器
    m_smtpManager.SetLogManager(logManager);
}

// 检查用户名是否可用并生成挑战值
std::pair<bool, std::pair<int, std::string>> UserManager::CheckUsernameAndGenerateChallenges(const std::string& username) {
    // 检查用户名是否已存在
    if (IsUsernameExists(username)) {
        return { false, { 0, "" } };
    }

    // 生成挑战值
    int n = GenerateDefaultChallengeN();
    std::string r = GenerateRandomChallengeR();
    return { true, { n, r } };
}

bool UserManager::RegisterUserWithHashedPassword(const std::string& username, const std::string& plainPassword, 
    const std::string& email, const std::string& phone, UserType userType) {

    // 检查用户名是否已存在
    if (IsUsernameExists(username)) {
        // 记录注册失败日志
        if (logManager) {
            logManager->AddLogEntry(LogType::REGISTER, username, "注册失败：用户名已存在", "127.0.0.1");
        }
        return false;
    }

    // 确保密码复杂性
    if (!CheckPasswordComplexity(plainPassword)) {
        if (logManager) {
            logManager->AddLogEntry(LogType::REGISTER, username, "注册失败：密码不符合复杂性要求", "127.0.0.1");
        }
        return false;
    }

    // 对于安全管理员和审计管理员，默认设置为已审核通过状态
    UserApprovalStatus approvalStatus = UserApprovalStatus::PENDING;
    if (userType == UserType::SECURITY_ADMIN || userType == UserType::AUDIT_ADMIN) {
        approvalStatus = UserApprovalStatus::APPROVED;
    }

    // 🔧 所有用户(包括管理员)都使用挑战响应机制
    bool useMultipleHash = true;
    
    // 生成挑战值
    int challengeN = GenerateDefaultChallengeN();
    std::string challengeR = GenerateRandomChallengeR();
    
    // 所有用户都使用多重哈希
    std::string hashedPassword = HashPasswordMultiple(plainPassword, challengeR, challengeN);
    
    // 创建新用户，设置挑战值
    UserInfo newUser(username, hashedPassword, email, phone, userType, approvalStatus);
    newUser.challengeN = challengeN;
    newUser.challengeR = challengeR;
    newUser.useMultipleHash = useMultipleHash;
    
    users.push_back(newUser);

    // 记录注册成功日志
    if (logManager) {
        std::string userTypeStr = GetUserTypeString(userType);
        std::string logDetails = "用户注册成功 (类型: " + userTypeStr + ")";
        logManager->AddLogEntry(LogType::REGISTER, username, logDetails, "127.0.0.1");
    }

    // 保存到文件或数据库
    if (m_bConnected) {
        return SaveUsersToDatabase();
    }
    else {
        return SaveUsersToDatabase();
    }
}

// 兼容旧版本的注册函数
bool UserManager::RegisterUser(const std::string& username, const std::string& password, const std::string& email, const std::string& phone, UserType userType) {
    // 直接调用更新后的注册函数，传入明文密码
    return RegisterUserWithHashedPassword(username, password, email, phone, userType);
}

// 公共方法：带挑战值的用户注册
bool UserManager::RegisterUserWithChallenges(const std::string& username, const std::string& password, const std::string& email, const std::string& phone, UserType userType) {
    // 调用更新后的注册函数，传入明文密码
    return RegisterUserWithHashedPassword(username, password, email, phone, userType);
}

bool UserManager::GetUserChallenges(const std::string& username, int& challengeN, std::string& challengeR) {
    // 检查用户是否被锁定
    if (IsUserLocked(username)) {
        return false;
    }

    // 查找用户
    for (const auto& user : users) {
        if (user.username == username) {
            // 检查用户是否已审核通过
            if (user.approvalStatus != UserApprovalStatus::APPROVED) {
                return false;
            }

            // 返回挑战值
            challengeN = user.challengeN;
            challengeR = user.challengeR;
            return true;
        }
    }

    return false; // 用户不存在
}

bool UserManager::LoginUserWithMultipleHash(const std::string& username, const std::string& nthHashPassword, UserType& userType) {
    // 首先检查用户是否被锁定
    if (IsUserLocked(username)) {
        // 记录锁定状态下的登录尝试
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username,
                "尝试登录已锁定账户", "127.0.0.1");
        }
        return false; // 直接返回，不增加失败次数
    }

    // 本地登录逻辑
    for (auto& user : users) {
        if (user.username == username) {
            // 再次检查锁定状态（双重保险）
            if (IsUserLocked(username)) {
                return false;
            }

            // 检查用户是否已审核通过
            if (user.approvalStatus != UserApprovalStatus::APPROVED) {
                if (logManager) {
                    std::string statusMsg;
                    if (user.approvalStatus == UserApprovalStatus::PENDING) {
                        statusMsg = "登录失败：账户待审核";
                    } else if (user.approvalStatus == UserApprovalStatus::REJECTED) {
                        statusMsg = "登录失败：账户已被拒绝";
                    } else {
                        statusMsg = "登录失败：账户未通过审核";
                    }
                    logManager->AddLogEntry(LogType::LOGIN, username, statusMsg, "127.0.0.1");
                }
                return false;
            }

            // 验证密码：对客户端发送的n次哈希后的密码再进行一次哈希，然后与数据库中的密码比较
            std::string nextHash = HashPassword(nthHashPassword);
            if (nextHash == user.password) {
                // 登录成功，重置失败次数
                user.failedLoginAttempts = 0;
                userType = user.userType;

                // 更新密码为客户端发送的n次哈希后的密码
                user.password = nthHashPassword;

                // 处理挑战值逻辑
                if (user.challengeN > 0) {
                    user.challengeN--;

                    // 当n减到1时，重置挑战值和随机值（避免减到0）
                    if (user.challengeN == 1) {
                        ResetUserChallenges(user);
                    }
                }
                // 当n为0时，自动重置挑战值
                else if (user.challengeN == 0) {
                    ResetUserChallenges(user);
                    
                    // 立即保存重置后的挑战值，确保生效
                    if (m_bConnected) {
                        SaveUsersToDatabase();
                    }
                    else {
                        SaveUsersToFile();
                    }
                }

                // 记录登录成功日志
                if (logManager) {
                    std::string userTypeStr = GetUserTypeString(user.userType);
                    std::string logDetails = "登录成功 (用户类型: " + userTypeStr + ")";
                    logManager->AddLogEntry(LogType::LOGIN, username, logDetails, "127.0.0.1");
                }

                // 保存更新后的用户信息
                if (m_bConnected) {
                    SaveUsersToDatabase();
                }
                else {
                    SaveUsersToFile();
                }
                return true;
            }
            else {
                // 登录失败，增加失败次数（只有在未锁定时）
                user.failedLoginAttempts++;

                // 如果失败次数达到最大限制，设置锁定开始时间和结束时间
                if (user.failedLoginAttempts >= MAX_FAILED_ATTEMPTS) {
                    // 使用time_t获取当前时间，更可靠
                    time_t now = time(nullptr);
                    
                    // 设置锁定开始时间（当前时间）
                    struct tm* startTimeInfo = localtime(&now);
                    char startBuffer[20];
                    strftime(startBuffer, sizeof(startBuffer), "%Y-%m-%d %H:%M:%S", startTimeInfo);
                    user.lockoutStartTime = startBuffer;
                    
                    // 设置锁定结束时间（当前时间加锁定时长）
                    time_t lockoutTime = now + LOCKOUT_DURATION;
                    struct tm* endTimeInfo = localtime(&lockoutTime);
                    char endBuffer[20];
                    strftime(endBuffer, sizeof(endBuffer), "%Y-%m-%d %H:%M:%S", endTimeInfo);
                    user.lockoutEndTime = endBuffer;

                    // 记录锁定日志
                    if (logManager) {
                        std::string lockoutMsg = "账户因多次失败尝试被锁定，锁定时长" + 
                            std::to_string(LOCKOUT_DURATION / 60) + "分钟";
                        logManager->AddLogEntry(LogType::LOGIN, username, lockoutMsg, "127.0.0.1");
                    }
                }

                // 保存更新后的用户信息
                if (m_bConnected) {
                    SaveUsersToDatabase();
                }
                else {
                    SaveUsersToFile();
                }
                return false;
            }
        }
    }
    
    // 用户名不存在的情况
    if (logManager) {
        logManager->AddLogEntry(LogType::LOGIN, username, "登录失败：用户名不存在", "127.0.0.1");
    }
    
    return false;
}

// 兼容旧版本的登录函数
bool UserManager::LoginUser(const std::string& username, const std::string& password, UserType& userType) {
    // 首先检查用户是否被锁定
    if (IsUserLocked(username)) {
        // 记录锁定状态下的登录尝试
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username,
                "尝试登录已锁定账户", "127.0.0.1");
        }
        return false; // 直接返回，不增加失败次数
    }

    // 本地登录逻辑
    for (auto& user : users) {
        if (user.username == username) {
            // 再次检查锁定状态（双重保险）
            if (IsUserLocked(username)) {
                return false;
            }

            // 检查用户是否已审核通过
            if (user.approvalStatus != UserApprovalStatus::APPROVED) {
                if (logManager) {
                    std::string statusMsg;
                    if (user.approvalStatus == UserApprovalStatus::PENDING) {
                        statusMsg = "登录失败：账户待审核";
                    } else if (user.approvalStatus == UserApprovalStatus::REJECTED) {
                        statusMsg = "登录失败：账户已被拒绝";
                    } else {
                        statusMsg = "登录失败：账户未通过审核";
                    }
                    logManager->AddLogEntry(LogType::LOGIN, username, statusMsg, "127.0.0.1");
                }
                return false;
            }

            // 验证密码
            bool passwordVerified = false;
            if (user.useMultipleHash) {
                // 使用多重哈希验证，使用用户的challengeN作为迭代次数
                passwordVerified = VerifyPasswordMultiple(password, user.challengeR, user.challengeN, user.password);
            } else {
                // 使用单次哈希验证
                passwordVerified = VerifyPassword(password, user.password);
            }
            
            if (passwordVerified) {
                // 登录成功，重置失败次数
                user.failedLoginAttempts = 0;
                userType = user.userType;

                // 处理挑战值逻辑（仅对多重哈希用户有效）
                if (user.useMultipleHash && user.challengeN > 0) {
                    user.challengeN--;

                    // 当n减到1时，重置挑战值（避免减到0）
                    if (user.challengeN == 1) {
                        ResetUserChallenges(user);
                    }
                }
                // 当n为0时，自动重置挑战值
                else if (user.useMultipleHash && user.challengeN == 0) {
                    ResetUserChallenges(user);
                    
                    // 立即保存重置后的挑战值，确保生效
                    if (m_bConnected) {
                        SaveUsersToDatabase();
                    }
                    else {
                        SaveUsersToFile();
                    }
                }

                // 记录登录成功日志
                if (logManager) {
                    std::string userTypeStr = GetUserTypeString(user.userType);
                    std::string logDetails = "登录成功 (用户类型: " + userTypeStr + ")";
                    logManager->AddLogEntry(LogType::LOGIN, username, logDetails, "127.0.0.1");
                }

                // 保存更新后的用户信息
                if (m_bConnected) {
                    SaveUsersToDatabase();
                }
                else {
                    SaveUsersToFile();
                }
                return true;
            }
            else {
                // 登录失败，增加失败次数（只有在未锁定时）
                user.failedLoginAttempts++;

                // 如果失败次数达到最大限制，设置锁定开始时间和结束时间
                if (user.failedLoginAttempts >= MAX_FAILED_ATTEMPTS) {
                    // 使用time_t获取当前时间，更可靠
                    time_t now = time(nullptr);
                    
                    // 设置锁定开始时间（当前时间）
                    struct tm* startTimeInfo = localtime(&now);
                    char startBuffer[20];
                    strftime(startBuffer, sizeof(startBuffer), "%Y-%m-%d %H:%M:%S", startTimeInfo);
                    user.lockoutStartTime = startBuffer;
                    
                    // 设置锁定结束时间（当前时间加锁定时长）
                    time_t lockoutTime = now + LOCKOUT_DURATION;
                    struct tm* endTimeInfo = localtime(&lockoutTime);
                    char endBuffer[20];
                    strftime(endBuffer, sizeof(endBuffer), "%Y-%m-%d %H:%M:%S", endTimeInfo);
                    user.lockoutEndTime = endBuffer;

                    // 记录锁定日志
                    if (logManager) {
                        std::string lockoutMsg = "账户因多次失败尝试被锁定，锁定时长" + 
                            std::to_string(LOCKOUT_DURATION / 60) + "分钟";
                        logManager->AddLogEntry(LogType::LOGIN, username, lockoutMsg, "127.0.0.1");
                    }
                }

                // 保存更新后的用户信息
                if (m_bConnected) {
                    SaveUsersToDatabase();
                }
                else {
                    SaveUsersToFile();
                }
                return false;
            }
        }
    }
    
    // 用户名不存在的情况
    if (logManager) {
        logManager->AddLogEntry(LogType::LOGIN, username, "登录失败：用户名不存在", "127.0.0.1");
    }
    
    return false;
}

// 验证当前密码（仅用于修改密码时的验证，不修改用户状态）
bool UserManager::VerifyCurrentPassword(const std::string& username, const std::string& password) {
    // 检查用户是否被锁定
    if (IsUserLocked(username)) {
        return false;
    }

    // 🔧 关键修复：对于 Lamport 哈希链用户，使用网络验证
    // 因为客户端的 N 和 R 可能与服务器不同步
    // 服务器才是唯一的真实数据源
    
    // 查找用户
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        return false;
    }
    
    const UserInfo& user = users[userIndex];
    
    // 检查用户是否已审核通过
    if (user.approvalStatus != UserApprovalStatus::APPROVED) {
        return false;
    }
    
    // 对于多重哈希用户,使用网络验证
    if (user.useMultipleHash && m_useNetwork && m_networkManager.IsConnected()) {
        // 从服务器获取最新的挑战值
        int serverN = 0;
        std::string serverR = "";
        
        if (!ProcessNetworkGetLoginChallenges(username, serverN, serverR)) {
            // 网络获取失败，使用本地验证
#ifdef _DEBUG
            OutputDebugString(_T("[VerifyCurrentPassword] 网络获取挑战值失败，使用本地验证"));
#endif
        } else {
            // 🔧 关键修复:根据记忆,修改密码时的当前密码验证应该:
            // 1. 使用服务器返回的 N 和 R
            // 2. 与服务器数据库中的哈希值比较(通过网络请求验证)
            // 而不是与本地缓存的 user.password 比较
            
            // 🔧 特殊处理:如果服务器返回 N=0 或 R为空,说明数据损坏,使用单次哈希验证
            std::string calculatedHash;
            if (serverR.empty()) {
#ifdef _DEBUG
                OutputDebugString(_T("[VerifyCurrentPassword] 检测到R为空,使用单次哈希验证"));
#endif
                // R为空才是真正的单次哈希
                calculatedHash = HashPassword(password);
            } else if (serverN == 0) {
#ifdef _DEBUG
                OutputDebugString(_T("[VerifyCurrentPassword] 检测到N=0,但R有效,计算H^1(pwd+R)"));
#endif
                // 🔐 关键修复：当N=0时，服务器存储的是 H^1(pwd+R)
                // 我们需要发送 H^1(pwd+R) 进行验证
                calculatedHash = HashPasswordMultiple(password, serverR, 1);
            } else {
                // 正常的 Lamport 哈希链
                calculatedHash = HashPasswordMultiple(password, serverR, serverN);
            }
            
            // 通过网络向服务器验证这个哈希值
            // 🔧 关键修复:必须添加 \n\n 结束符,否则服务器无法判断请求结束
            std::string request = "VERIFY_PASSWORD|" + username + "|" + calculatedHash + "\n\n";
            std::string response = m_networkManager.SendRequest(request);
            
            bool verified = false;
            if (!response.empty() && response.find("VERIFIED") != std::string::npos) {
                verified = true;
            }
            
#ifdef _DEBUG
            CString debugMsg;
            debugMsg.Format(_T("[VerifyCurrentPassword] 网络验证\n"
                "用户: %s\n"
                "服务器N: %d, 本地N: %d\n"
                "服务器R: %s\n"
                "本地R: %s\n"
                "计算哈希: %s\n"
                "服务器响应: %s\n"
                "验证结果: %d"),
                CString(username.c_str()),
                serverN, user.challengeN,
                CString(serverR.c_str()),
                CString(user.challengeR.c_str()),
                CString(calculatedHash.c_str()),
                CString(response.c_str()),
                verified);
            OutputDebugString(debugMsg);
#endif
            
            return verified;
        }
    }
    
    // 对于单次哈希用户或网络不可用时，使用本地验证
    bool passwordVerified = false;
    if (user.useMultipleHash) {
        // 🔧 关键修复：Lamport用户的本地验证逻辑
        // 客户端内存中：challengeN, challengeR, password (这是H^(N+1)，因为从数据库加载的)
        // 验证逻辑：计算 H(H^N(pwd+R)) 应该等于 H^(N+1)(pwd+R)
        // 即：先计算 H^N，再哈希一次，与数据库的 H^(N+1) 比较
        
        std::string hashN = HashPasswordMultiple(password, user.challengeR, user.challengeN);
        std::string hashNPlus1 = HashPassword(hashN);  // H(H^N) = H^(N+1)
        passwordVerified = (hashNPlus1 == user.password);
        
#ifdef _DEBUG
        CString debugMsg;
        debugMsg.Format(_T("[VerifyCurrentPassword] 本地验证\n"
            "用户: %s\n"
            "challengeN: %d\n"
            "challengeR: %s\n"
            "计算H^N: %s\n"
            "计算H^(N+1): %s\n"
            "数据库哈希: %s\n"
            "验证结果: %d"),
            CString(username.c_str()),
            user.challengeN,
            CString(user.challengeR.c_str()),
            CString(hashN.c_str()),
            CString(hashNPlus1.c_str()),
            CString(user.password.c_str()),
            passwordVerified);
        OutputDebugString(debugMsg);
#endif
    } else {
        // 使用单次哈希验证（admin/audit用户）
        passwordVerified = VerifyPassword(password, user.password);
        
#ifdef _DEBUG
        CString debugMsg;
        debugMsg.Format(_T("[VerifyCurrentPassword] 用户: %s (单次哈希), 验证结果: %d"),
            CString(username.c_str()), passwordVerified);
        OutputDebugString(debugMsg);
#endif
    }
    
    return passwordVerified;
}

std::string UserManager::SendOTPForRegistration(const std::string& target, OTPSendMethod method, std::string& errorMsg) {
    if (!m_otpManager) {
        errorMsg = "OTP管理器未初始化";
        return "";
    }

    // 生成并发送OTP
    std::string sessionId = m_otpManager->GenerateAndSendOTP(
        "", target, method, "用户注册", &errorMsg);
    
    return sessionId;
}

bool UserManager::VerifyOTPForRegistration(const std::string& sessionId, const std::string& otpCode, std::string& errorMsg) {
    if (!m_otpManager) {
        errorMsg = "OTP管理器未初始化";
        return false;
    }

    return m_otpManager->VerifyOTP(sessionId, otpCode, &errorMsg);
}

bool UserManager::IsEmailOTPVerified(const std::string& email) const {
    for (const auto& user : users) {
        if (user.email == email) {
            return user.emailOTPVerified;
        }
    }
    return false;
}

bool UserManager::IsPhoneOTPVerified(const std::string& phone) const {
    for (const auto& user : users) {
        if (user.phone == phone) {
            return user.phoneOTPVerified;
        }
    }
    return false;
}

std::string UserManager::SendOTPForLogin(const std::string& username, OTPSendMethod method, std::string& errorMsg) {
    if (!m_otpManager) {
        errorMsg = "OTP管理器未初始化";
        return "";
    }

    // 获取用户信息
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        errorMsg = "用户不存在";
        return "";
    }

    const UserInfo& user = users[userIndex];
    std::string target;

    // 根据发送方式选择目标地址
    if (method == OTPSendMethod::EMAIL) {
        target = user.email;
    } else if (method == OTPSendMethod::SMS) {
        target = user.phone;
    } else {
        errorMsg = "不支持的OTP发送方式";
        return "";
    }

    if (target.empty()) {
        errorMsg = method == OTPSendMethod::EMAIL ? "用户未设置邮箱" : "用户未设置手机号";
        return "";
    }

    // 生成并发送OTP
    std::string sessionId = m_otpManager->GenerateAndSendOTP(
        username, target, method, "用户登录", &errorMsg);
    
    return sessionId;
}

bool UserManager::VerifyOTPForLogin(const std::string& sessionId, const std::string& otpCode, std::string& errorMsg) {
    if (!m_otpManager) {
        errorMsg = "OTP管理器未初始化";
        return false;
    }

    return m_otpManager->VerifyOTP(sessionId, otpCode, &errorMsg);
}

bool UserManager::IsUserOTPRequired(const std::string& username) const {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        return false;
    }

    const UserInfo& user = users[userIndex];
    
    // 对于安全管理员和审计管理员，强制要求OTP验证
    if (user.userType == UserType::SECURITY_ADMIN || user.userType == UserType::AUDIT_ADMIN) {
        return true;
    }
    
    // 对于普通用户，只有在绑定了邮箱或手机号时才要求OTP验证
    return !user.email.empty() || !user.phone.empty();
}

bool UserManager::CheckUserOTPVerificationStatus(const std::string& username) const {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        return false;
    }

    const UserInfo& user = users[userIndex];
    
    // 检查OTP验证状态
    // 如果用户有邮箱，返回邮箱验证状态；否则返回手机号验证状态
    if (!user.email.empty()) {
        return user.emailOTPVerified;
    } else if (!user.phone.empty()) {
        return user.phoneOTPVerified;
    }
    
    // 如果用户没有绑定任何联系方式，返回true（不需要OTP验证）
    return true;
}

bool UserManager::ForgotPassword(const std::string& username, const std::string& email, const std::string& newPassword) {
    // 首先检查用户审核状态
    int userIndex = FindUser(username);
    if (userIndex != -1) {
        const UserInfo& user = users[userIndex];
        if (user.approvalStatus != UserApprovalStatus::APPROVED) {
            // 记录日志：用户未审核通过，无法重置密码
            std::string logMsg = "通过邮箱重置密码失败：用户未审核通过";
            if (logManager) {
                logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
            }
            SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
            return false;
        }
    }

    // 验证邮箱
    if (!IsEmailMatch(username, email)) {
        // 记录日志：邮箱不匹配
        std::string logMsg = "通过邮箱重置密码失败：邮箱不匹配";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        return false;
    }

    // 检查新密码是否为空
    if (newPassword.empty()) {
        // 记录日志：新密码为空
        std::string logMsg = "通过邮箱重置密码失败：新密码为空";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        return false;
    }

    // 🔧 关键修复：使用与 UpdateUserPassword 相同的逻辑
    // 直接调用 UpdateUserPassword 方法，确保使用网络协议，服务器存储 H^1001
    bool result = UpdateUserPassword(username, newPassword);
    
    if (result) {
        // 记录成功日志
        std::string logMsg = "通过邮箱重置密码成功";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
    } else {
        // 记录失败日志
        std::string logMsg = "通过邮箱重置密码失败：更新密码失败";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
    }
    
    return result;
}

bool UserManager::ForgotPasswordByPhone(const std::string& username, const std::string& phone, const std::string& newPassword) {
    // 验证手机号
    if (!IsPhoneMatch(username, phone)) {
        // 记录日志：手机号不匹配
        std::string logMsg = "通过手机号重置密码失败：手机号不匹配";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        return false;
    }

    // 检查用户审核状态
    int userIndex = FindUser(username);
    if (userIndex != -1) {
        const UserInfo& user = users[userIndex];
        if (user.approvalStatus != UserApprovalStatus::APPROVED) {
            // 记录日志：用户未审核通过
            std::string logMsg = "通过手机号重置密码失败：用户未审核通过";
            if (logManager) {
                logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
            }
            SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
            return false;
        }
    }

    // 检查新密码是否为空
    if (newPassword.empty()) {
        // 记录日志：新密码为空
        std::string logMsg = "通过手机号重置密码失败：新密码为空";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        return false;
    }

    // 🔧 关键修复：使用与 UpdateUserPassword 相同的逻辑
    // 直接调用 UpdateUserPassword 方法，确保使用网络协议，服务器存储 H^1001
    bool result = UpdateUserPassword(username, newPassword);
    
    if (result) {
        // 记录成功日志
        std::string logMsg = "通过手机号重置密码成功";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
    } else {
        // 记录失败日志
        std::string logMsg = "通过手机号重置密码失败：更新密码失败";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
    }
    
    return result;
}

bool UserManager::VerifyPhoneAndAllowPasswordReset(const std::string& username, const std::string& phone) {
    bool match = IsPhoneMatch(username, phone);
    
    // 记录验证日志
    if (match) {
        std::string logMsg = "手机号验证成功，允许重置密码";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
    } else {
        std::string logMsg = "手机号验证失败，拒绝重置密码";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, logMsg, "127.0.0.1");
    }
    
    return match;
}

bool UserManager::UpdateUserPassword(const std::string& username, const std::string& newPassword) {
    // 检查新密码是否为空
    if (newPassword.empty()) {
        // 记录日志：新密码为空
        std::string logMsg = "更新密码失败：新密码为空";
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, logMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::LOGIN, username, logMsg, "127.0.0.1");
        return false;
    }

    // 更新用户密码
    for (std::vector<UserInfo>::iterator it = users.begin(); it != users.end(); ++it) {
        UserInfo& user = *it;
        if (user.username == username) {
            // 根据用户类型选择正确的哈希方法计算当前密码的哈希值
            std::string currentPasswordHash = user.password;
            bool isPasswordSame = false;
            
            if (user.useMultipleHash) {
                // 多重哈希用户
                isPasswordSame = VerifyPasswordMultiple(newPassword, user.challengeR, user.challengeN, currentPasswordHash);
            } else {
                // 单次哈希用户
                isPasswordSame = VerifyPassword(newPassword, currentPasswordHash);
            }
            
            if (isPasswordSame) {
                // 记录日志：新密码与旧密码相同
                std::string logMsg = "更新密码失败：新密码与旧密码相同";
                if (logManager) {
                    logManager->AddLogEntry(LogType::LOGIN, username, logMsg, "127.0.0.1");
                }
                SaveLogToDatabase(LogType::LOGIN, username, logMsg, "127.0.0.1");
                return false;
            }
            
            // 根据用户类型选择正确的哈希方法处理新密码
            if (user.useMultipleHash) {
                // 🔧 关键修复：对于 Lamport 哈希链用户，必须通过网络协议修改密码
                // 不能本地直接存储 Hash^N，必须让服务器存储 Hash^(N+1)
                
                // 生成32位随机字符串作为challengeR
                std::string newR = GenerateRandomChallengeR(32);
                int newN = 1000;
                
                // 客户端计算 Hash^1000(newPassword + newR)
                std::string hash1000 = HashPasswordMultiple(newPassword, newR, newN);
                
#ifdef _DEBUG
                CString debugMsg;
                debugMsg.Format(_T("[UpdateUserPassword] \u4fee\u6539\u5bc6\u7801\u8c03\u8bd5\n"
                    "\u7528\u6237: %s\n"
                    "\u65b0\u5bc6\u7801: %s\n"
                    "\u65b0R: %s\n"
                    "\u65b0N: %d\n"
                    "newPassword + newR: %s\n"
                    "H^1000(newPassword + newR): %s\n"),
                    CString(username.c_str()),
                    CString(newPassword.c_str()),
                    CString(newR.c_str()),
                    newN,
                    CString((newPassword + newR).c_str()),
                    CString(hash1000.c_str()));
                OutputDebugString(debugMsg);
#endif
                
                // 通过网络请求更新密码（服务器会存储 Hash^1001）
                if (m_useNetwork && m_networkManager.IsConnected()) {
                    std::string request = "CHANGE_PASSWORD|" + username + "|" + hash1000 + "|" + newR + "|" + std::to_string(newN) + "\n\n";
                    std::string response = m_networkManager.SendRequestWithRetry(request);
                    
                    std::vector<std::string> tokens = NetworkManager::ParseResponse(response);
                    if (tokens.size() >= 2 && tokens[0] == "SUCCESS") {
                        // 🔧 关键修复：服务器已经正确存储了 Hash^1001
                        // 修改密码成功后，从数据库重新加载用户数据，获取服务器刚写入的正确的 H^1001
                        if (m_bConnected) {
                            LoadUsersFromDatabase();
                        }
                        
                        // 记录成功日志
                        std::string logMsg = "通过网络协议更新密码成功";
                        if (logManager) {
                            logManager->AddLogEntry(LogType::LOGIN, username, logMsg, "127.0.0.1");
                        }
                        SaveLogToDatabase(LogType::LOGIN, username, logMsg, "127.0.0.1");
                        
                        return true;
                    } else {
                        // 服务器更新失败
                        std::string logMsg = "网络协议更新密码失败：" + (tokens.size() > 1 ? tokens[1] : "Unknown");
                        if (logManager) {
                            logManager->AddLogEntry(LogType::LOGIN, username, logMsg, "127.0.0.1");
                        }
                        SaveLogToDatabase(LogType::LOGIN, username, logMsg, "127.0.0.1");
                        return false;
                    }
                } else {
                    // 网络不可用，不允许修改密码（避免数据不同步）
                    std::string logMsg = "更新密码失败：网络不可用，Lamport用户必须通过网络修改密码";
                    if (logManager) {
                        logManager->AddLogEntry(LogType::LOGIN, username, logMsg, "127.0.0.1");
                    }
                    SaveLogToDatabase(LogType::LOGIN, username, logMsg, "127.0.0.1");
                    return false;
                }
            } else {
                // 单次哈希用户 - 使用原始哈希方法
                user.password = HashPassword(newPassword);
                
                // 保存更新后的用户信息
                if (m_bConnected) {
                    SaveUsersToDatabase();
                }
                else {
                    SaveUsersToFile();
                }
                
                // 记录成功日志
                std::string logMsg = "更新密码成功";
                if (logManager) {
                    logManager->AddLogEntry(LogType::LOGIN, username, logMsg, "127.0.0.1");
                }
                SaveLogToDatabase(LogType::LOGIN, username, logMsg, "127.0.0.1");
                
                return true;
            }
        }
    }
    
    // 用户不存在的情况
    std::string logMsg = "更新密码失败：用户不存在";
    if (logManager) {
        logManager->AddLogEntry(LogType::LOGIN, username, logMsg, "127.0.0.1");
    }
    SaveLogToDatabase(LogType::LOGIN, username, logMsg, "127.0.0.1");
    return false;
}

bool UserManager::IsUsernameExists(const std::string& username) {
    for (const auto& user : users) {
        if (user.username == username) {
            return true;
        }
    }
    return false;
}

bool UserManager::IsEmailMatch(const std::string& username, const std::string& email) {
    for (const auto& user : users) {
        if (user.username == username && user.email == email) {
            return true;
        }
    }
    return false;
}

bool UserManager::IsPhoneMatch(const std::string& username, const std::string& phone) {
    for (const auto& user : users) {
        if (user.username == username && user.phone == phone) {
            return true;
        }
    }
    return false;
}

bool UserManager::SaveLogToDatabase(LogType type, const std::string& username, const std::string& details, const std::string& ipAddress) {
    if (!m_bConnected || !m_pConnection) {
        return false;
    }

    try {
        // 获取当前时间
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);

        // 转换时间为字符串格式
        tm local_tm;
        localtime_s(&local_tm, &time_t);
        char timeStr[20];
        strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &local_tm);

        // 构建SQL语句
        std::string sqlStr = "INSERT INTO AuditLogs (Timestamp, LogType, Username, Details, IpAddress) VALUES ('" +
            std::string(timeStr) + "', " +
            std::to_string(static_cast<int>(type)) + ", '" +
            username + "', '" +
            details + "', '" +
            ipAddress + "')";

        // UTF-8 → UTF-16 转换，防止SQL中中文乱码
        int wlen = MultiByteToWideChar(CP_UTF8, 0, sqlStr.c_str(), -1, nullptr, 0);
        std::wstring wstr(wlen, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, sqlStr.c_str(), -1, &wstr[0], wlen);
        _bstr_t insertSQL(wstr.c_str());
        _CommandPtr pCommand = m_pConnection->Execute(insertSQL, NULL, adCmdText);

        return true;
    }
    catch (_com_error&) {
        return false;
    }
}

std::vector<LogEntry> UserManager::LoadLogsFromDatabase() {
    // 无参数版本调用带时间范围的重载，使用空字符串表示不过滤
    return LoadLogsFromDatabase("", "");
}

std::vector<LogEntry> UserManager::LoadLogsFromDatabase(const std::string& startTime, const std::string& endTime) {
    std::vector<LogEntry> logs;

    if (!m_bConnected || !m_pConnection) {
        return logs;
    }

    try {
        _CommandPtr pCommand;
        pCommand.CreateInstance(__uuidof(Command));
        pCommand->ActiveConnection = m_pConnection;
        
        // 构建基础SQL查询
        std::string sqlQuery = "SELECT Timestamp, LogType, Username, Details, IpAddress FROM AuditLogs";
        
        // 添加时间范围过滤条件
        std::string whereClause = "";
        if (!startTime.empty()) {
            whereClause += " WHERE Timestamp >= '" + startTime + "'";
        }
        if (!endTime.empty()) {
            if (whereClause.empty()) {
                whereClause += " WHERE";
            } else {
                whereClause += " AND";
            }
            whereClause += " Timestamp <= '" + endTime + "'";
        }
        
        // 添加排序
        sqlQuery += whereClause + " ORDER BY Timestamp DESC";
        
        pCommand->CommandText = sqlQuery.c_str();
        pCommand->CommandType = adCmdText;

        _RecordsetPtr pRecordset = pCommand->Execute(NULL, NULL, adCmdText);

        while (!pRecordset->EndOfFile) {
            LogEntry logEntry;

            _bstr_t bstrTimestamp = pRecordset->Fields->GetItem("Timestamp")->Value;
            logEntry.timestamp = WideToUtf8(bstrTimestamp);

            logEntry.type = static_cast<LogType>((long)pRecordset->Fields->GetItem("LogType")->Value);

            _bstr_t bstrUsername = pRecordset->Fields->GetItem("Username")->Value;
            logEntry.username = WideToUtf8(bstrUsername);

            _bstr_t bstrDetails = pRecordset->Fields->GetItem("Details")->Value;
            logEntry.details = WideToUtf8(bstrDetails);

            _bstr_t bstrIpAddress = pRecordset->Fields->GetItem("IpAddress")->Value;
            logEntry.ipAddress = WideToUtf8(bstrIpAddress);

            logs.push_back(logEntry);
            pRecordset->MoveNext();
        }
    }
    catch (_com_error&) {
        // 返回空的日志列表
    }

    return logs;
}

std::string UserManager::GenerateRandomPassword(int length) {
    const std::string charset = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    std::default_random_engine rng(static_cast<unsigned int>(std::time(nullptr)));
    std::uniform_int_distribution<> dist(0, static_cast<int>(charset.length()) - 1);

    std::string password;
    for (int i = 0; i < length; ++i) {
        password += charset[dist(rng)];
    }

    return password;
}

std::string UserManager::HashPassword(const std::string& password) {
    // 🔧 关键修复:直接实现单次SHA1哈希,不要调用HashPasswordMultiple
    // 避免引入额外的逻辑导致与HashPasswordMultiple不一致
    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    BYTE rgbHash[20];  // SHA1 produces 20 bytes
    DWORD cbHash = 20;
    std::string hexString;

    // Acquire cryptographic provider
    if (!CryptAcquireContext(&hProv, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        return "";  // Return empty string on failure
    }

    // Create hash object
    if (!CryptCreateHash(hProv, CALG_SHA1, 0, 0, &hHash)) {
        CryptReleaseContext(hProv, 0);
        return "";  // Return empty string on failure
    }

    // Hash the data
    if (!CryptHashData(hHash, (BYTE*)password.c_str(), static_cast<DWORD>(password.length()), 0)) {
        CryptDestroyHash(hHash);
        CryptReleaseContext(hProv, 0);
        return "";  // Return empty string on failure
    }

    // Get the hash value
    if (CryptGetHashParam(hHash, HP_HASHVAL, rgbHash, &cbHash, 0)) {
        // Convert to hex string
        std::ostringstream oss;
        for (DWORD j = 0; j < cbHash; j++) {
            oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(rgbHash[j]);
        }
        hexString = oss.str();
    }

    // Clean up
    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);

    return hexString;
}

bool UserManager::VerifyPassword(const std::string& password, const std::string& hash) {
    return HashPassword(password) == hash;
}

std::string UserManager::HashPasswordMultiple(const std::string& password, const std::string& salt, int iterations) {
    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    BYTE rgbHash[20];  // SHA1 produces 20 bytes
    DWORD cbHash = 20;
    std::string hexString;
    
    // 组合密码和盐值
    std::string dataToHash = password + salt;
    
    // Acquire cryptographic provider
    if (!CryptAcquireContext(&hProv, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        return "";  // Return empty string on failure
    }
    
    for (int i = 0; i < iterations; i++) {
        // Create hash object
        if (!CryptCreateHash(hProv, CALG_SHA1, 0, 0, &hHash)) {
            CryptReleaseContext(hProv, 0);
            return "";  // Return empty string on failure
        }
        
        // Hash the data
        if (!CryptHashData(hHash, (BYTE*)dataToHash.c_str(), static_cast<DWORD>(dataToHash.length()), 0)) {
            CryptDestroyHash(hHash);
            CryptReleaseContext(hProv, 0);
            return "";  // Return empty string on failure
        }
        
        // Get the hash value
        if (CryptGetHashParam(hHash, HP_HASHVAL, rgbHash, &cbHash, 0)) {
            // Convert to hex string
            std::ostringstream oss;
            for (DWORD j = 0; j < cbHash; j++) {
                oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(rgbHash[j]);
            }
            hexString = oss.str();
            
            // 为下一次迭代准备数据
            if (i < iterations - 1) {
                dataToHash = hexString;
            }
        }
        
        // Clean up hash object
        CryptDestroyHash(hHash);
    }
    
    // Clean up cryptographic provider
    CryptReleaseContext(hProv, 0);
    
    return hexString;
}

bool UserManager::VerifyPasswordMultiple(const std::string& password, const std::string& salt, int iterations, const std::string& hash) {
    std::string hashedPassword = HashPasswordMultiple(password, salt, iterations);
    return hashedPassword == hash;
}

std::string UserManager::GenerateRandomChallengeR(int length) {
    const std::string charset = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()";
    std::string result;
    result.reserve(length);
    
    // 使用随机数生成器
    std::random_device rd;
    std::mt19937 generator(rd());
    std::uniform_int_distribution<> distribution(0, charset.size() - 1);
    
    for (int i = 0; i < length; i++) {
        result += charset[distribution(generator)];
    }
    
    return result;
}

int UserManager::GenerateDefaultChallengeN() {
    // 根据需求，设置一个合理的默认挑战值
    return 1000;  // 初始哈希次数为n+1=1001次
}

void UserManager::ResetUserChallenges(UserInfo& user) {
    // 重置用户的挑战值N和随机值R
    user.challengeN = GenerateDefaultChallengeN();
    user.challengeR = GenerateRandomChallengeR();
}

std::string UserManager::GetUserTypeString(UserType type) {
    switch (type) {
    case UserType::NORMAL_USER:
        return std::string("普通用户");
    case UserType::SECURITY_ADMIN:
        return std::string("安全管理员");
    case UserType::AUDIT_ADMIN:
        return std::string("审计管理员");
    case UserType::SYSTEM_ADMIN:
        return std::string("系统管理员");
    default:
        return std::string("未知类型");
    }
}

UserType UserManager::GetUserTypeFromString(const std::string& typeStr) {
    if (typeStr == std::string("普通用户")) {
        return UserType::NORMAL_USER;
    }
    else if (typeStr == std::string("安全管理员")) {
        return UserType::SECURITY_ADMIN;
    }
    else if (typeStr == std::string("审计管理员")) {
        return UserType::AUDIT_ADMIN;
    }
    else if (typeStr == std::string("系统管理员")) {
        return UserType::SYSTEM_ADMIN;
    }
    return UserType::NORMAL_USER;  // 默认返回普通用户
}

std::string UserManager::GetUserApprovalStatusString(UserApprovalStatus status) {
    switch (status) {
    case UserApprovalStatus::PENDING:
        return std::string("待审核");
    case UserApprovalStatus::APPROVED:
        return std::string("已审核通过");
    case UserApprovalStatus::REJECTED:
        return std::string("已拒绝");
    default:
        return std::string("未知状态");
    }
}

UserApprovalStatus UserManager::GetUserApprovalStatusFromString(const std::string& statusStr) {
    if (statusStr == std::string("待审核")) {
        return UserApprovalStatus::PENDING;
    }
    else if (statusStr == std::string("已审核通过")) {
        return UserApprovalStatus::APPROVED;
    }
    else if (statusStr == std::string("已拒绝")) {
        return UserApprovalStatus::REJECTED;
    }
    return UserApprovalStatus::APPROVED;  // 默认返回已审核通过
}

const std::vector<UserInfo>& UserManager::GetUsers() const {
    return users;
}

int UserManager::FindUser(const std::string& username) const {
    for (size_t i = 0; i < users.size(); ++i) {
        if (users[i].username == username) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool UserManager::AddUser(const UserInfo& user) {
    // 检查用户名是否已存在
    if (IsUsernameExists(user.username)) {
        // 记录日志：用户已存在
        if (logManager) {
            logManager->AddLogEntry(LogType::REGISTER, user.username, "添加用户失败：用户名已存在", "127.0.0.1");
        }
        return false;
    }

    users.push_back(user);

    // 保存到文件或数据库
    bool success = false;
    if (m_bConnected) {
        success = SaveUsersToDatabase();
    }
    else {
        success = SaveUsersToFile();
    }
    
    // 记录日志：添加用户
    if (success && logManager) {
        logManager->AddLogEntry(LogType::REGISTER, user.username, 
            "添加用户成功：" + GetUserTypeString(user.userType) + "，状态：" + 
            GetUserApprovalStatusString(user.approvalStatus), 
            "127.0.0.1");
    }
    
    return success;
}

bool UserManager::UpdateUser(const std::string& oldUsername, const UserInfo& updatedUser) {
    int index = FindUser(oldUsername);
    if (index == -1) {
        // 记录日志：用户不存在
        if (logManager) {
            logManager->AddLogEntry(LogType::ADMIN_ACCESS, oldUsername, "更新用户失败：用户不存在", "127.0.0.1");
        }
        return false;
    }

    // 更新用户信息
    users[index] = updatedUser;

    // 保存到文件或数据库
    bool success = false;
    if (m_bConnected) {
        success = SaveUsersToDatabase();
    }
    else {
        success = SaveUsersToFile();
    }
    
    // 记录日志：更新用户
    std::string logDetails = "更新用户成功：" + GetUserTypeString(updatedUser.userType) + "，状态：" + 
        GetUserApprovalStatusString(updatedUser.approvalStatus);
    if (success && logManager) {
        logManager->AddLogEntry(LogType::ADMIN_ACCESS, updatedUser.username, logDetails, "127.0.0.1");
    }
    if (success) {
        SaveLogToDatabase(LogType::ADMIN_ACCESS, updatedUser.username, logDetails, "127.0.0.1");
    }
    
    return success;
}

bool UserManager::DeleteUser(const std::string& username) {
    int index = FindUser(username);
    if (index == -1) {
        // 记录日志：用户不存在
        if (logManager) {
            logManager->AddLogEntry(LogType::ADMIN_ACCESS, username, "删除用户失败：用户不存在", "127.0.0.1");
        }
        SaveLogToDatabase(LogType::ADMIN_ACCESS, username, "删除用户失败：用户不存在", "127.0.0.1");
        return false;
    }
    
    // 保存用户类型和状态以便记录日志
    UserType userType = users[index].userType;
    UserApprovalStatus approvalStatus = users[index].approvalStatus;

    users.erase(users.begin() + index);

    // 保存到文件或数据库
    bool success = false;
    if (m_bConnected) {
        success = SaveUsersToDatabase();
    }
    else {
        success = SaveUsersToFile();
    }
    
    // 记录日志：删除用户
    std::string logDetails = "删除用户成功：" + GetUserTypeString(userType) + "，状态：" + 
        GetUserApprovalStatusString(approvalStatus);
    if (success && logManager) {
        logManager->AddLogEntry(LogType::ADMIN_ACCESS, username, logDetails, "127.0.0.1");
    }
    if (success) {
        SaveLogToDatabase(LogType::ADMIN_ACCESS, username, logDetails, "127.0.0.1");
    }
    
    return success;
}

bool UserManager::ApproveUser(const std::string& username) {
    int index = FindUser(username);
    if (index == -1) {
        // 记录日志：用户不存在
    if (logManager) {
        logManager->AddLogEntry(LogType::ADMIN_ACCESS, username, "审核用户失败：用户不存在", "127.0.0.1");
    }
    SaveLogToDatabase(LogType::ADMIN_ACCESS, username, "审核用户失败：用户不存在", "127.0.0.1");
    return false;
    }
    
    // 保存原始状态以便记录变更
    UserApprovalStatus oldStatus = users[index].approvalStatus;
    UserType userType = users[index].userType;

    users[index].approvalStatus = UserApprovalStatus::APPROVED;

    // 保存到文件或数据库
    bool success = false;
    if (m_bConnected) {
        success = SaveUsersToDatabase();
    }
    else {
        success = SaveUsersToFile();
    }
    
    // 记录日志：审核通过用户
    std::string logDetails = "审核通过用户：" + GetUserTypeString(userType) + 
        "，状态从" + GetUserApprovalStatusString(oldStatus) + "变更为已审核通过";
    if (success && logManager) {
        logManager->AddLogEntry(LogType::ADMIN_ACCESS, username, logDetails, "127.0.0.1");
    }
    if (success) {
        SaveLogToDatabase(LogType::ADMIN_ACCESS, username, logDetails, "127.0.0.1");
    }
    
    return success;
}

bool UserManager::RejectUser(const std::string& username) {
    int index = FindUser(username);
    if (index == -1) {
        // 记录日志：用户不存在
    if (logManager) {
        logManager->AddLogEntry(LogType::ADMIN_ACCESS, username, "拒绝用户失败：用户不存在", "127.0.0.1");
    }
    SaveLogToDatabase(LogType::ADMIN_ACCESS, username, "拒绝用户失败：用户不存在", "127.0.0.1");
    return false;
    }
    
    // 保存原始状态以便记录变更
    UserApprovalStatus oldStatus = users[index].approvalStatus;
    UserType userType = users[index].userType;

    users[index].approvalStatus = UserApprovalStatus::REJECTED;

    // 保存到文件或数据库
    bool success = false;
    if (m_bConnected) {
        success = SaveUsersToDatabase();
    }
    else {
        success = SaveUsersToFile();
    }
    
    // 记录日志：拒绝用户
    std::string logDetails = "拒绝用户：" + GetUserTypeString(userType) + 
        "，状态从" + GetUserApprovalStatusString(oldStatus) + "变更为已拒绝";
    if (success && logManager) {
        logManager->AddLogEntry(LogType::ADMIN_ACCESS, username, logDetails, "127.0.0.1");
    }
    if (success) {
        SaveLogToDatabase(LogType::ADMIN_ACCESS, username, logDetails, "127.0.0.1");
    }
    
    return success;
}

std::vector<UserInfo> UserManager::GetPendingUsers() const {
    std::vector<UserInfo> pendingUsers;
    for (const auto& user : users) {
        if (user.approvalStatus == UserApprovalStatus::PENDING) {
            pendingUsers.push_back(user);
        }
    }
    return pendingUsers;
}

// 网络请求处理方法
bool UserManager::ProcessNetworkGetLoginChallenges(const std::string& username, int& challengeN, std::string& challengeR)
{
    // 参数验证
    if (username.empty()) {
        // 记录日志：用户名为空
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, "未知用户", "获取登录挑战值失败：用户名为空", "127.0.0.1");
        }
        SaveLogToDatabase(LogType::LOGIN, "未知用户", "获取登录挑战值失败：用户名为空", "127.0.0.1");
        return false;
    }
    
    // 首先检查用户是否存在于本地
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        // 用户不存在，记录日志
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, "获取登录挑战值失败：用户不存在", "127.0.0.1");
        }
        SaveLogToDatabase(LogType::LOGIN, username, "获取登录挑战值失败：用户不存在", "127.0.0.1");
        return false;
    }

    // 本地生成挑战值的函数作为备选方案
    auto generateLocalChallenge = [&]() {
        try {
            // 生成随机挑战值N（使用简单的随机数）
            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_int_distribution<> distrib(1000, 9999);
            challengeN = distrib(gen);
            
            // 生成随机挑战值R（使用时间戳+随机数）
            std::time_t now = std::time(nullptr);
            std::string timeStr = std::to_string(now);
            std::uniform_int_distribution<> distribChar(0, 255);
            std::string randomStr;
            for (int i = 0; i < 16; i++) {
                randomStr += static_cast<char>(distribChar(gen));
            }
            challengeR = HashPassword(timeStr + randomStr).substr(0, 32);
            
            // 记录日志：本地生成挑战值成功
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, "本地生成登录挑战值成功", "127.0.0.1");
            }
            SaveLogToDatabase(LogType::LOGIN, username, "本地生成登录挑战值成功", "127.0.0.1");
            return true;
        }
        catch (const std::exception& ex) {
            // 记录日志：本地生成挑战值失败
            std::string errorMsg = "本地生成登录挑战值失败: ";
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, errorMsg + ex.what(), "127.0.0.1");
            }
            SaveLogToDatabase(LogType::LOGIN, username, errorMsg + ex.what(), "127.0.0.1");
            return false;
        }
    };

    // 检查网络状态并进行相应处理
    if (!m_useNetwork) {
        // 网络模式已禁用，直接使用本地认证
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, "网络模式已禁用，使用本地认证", "127.0.0.1");
        }
        return generateLocalChallenge();
    }
    
    if (!m_networkManager.IsConnected()) {
        // 未连接到服务器，尝试重连
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, "未连接到服务器，尝试重连", "127.0.0.1");
        }
        
        if (!m_networkManager.Reconnect()) {
            // 重连失败，记录并重试一次
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, "服务器重连失败，再试一次", "127.0.0.1");
            }
            
            // 等待片刻后再次尝试重连
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            if (!m_networkManager.Reconnect()) {
                // 重连两次都失败，回退到本地模式
                if (logManager) {
                    logManager->AddLogEntry(LogType::LOGIN, username, "服务器重连再次失败，使用本地认证", "127.0.0.1");
                }
                return generateLocalChallenge();
            }
        }
    }

    // 网络模式，尝试从服务器获取挑战值
    std::string request = "GET_LOGIN_CHALLENGES|" + username + "\n\n";
    std::string response = m_networkManager.SendRequestWithRetry(request);
    
    // 检查响应是否为空
    if (response.empty()) {
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, "网络获取挑战值失败：无响应", "127.0.0.1");
        }
        SaveLogToDatabase(LogType::LOGIN, username, "网络获取挑战值失败：无响应", "127.0.0.1");
        return generateLocalChallenge();
    }
    
    // 检查是否为错误响应
    if (response.substr(0, 5) == "ERROR") {
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, "网络获取挑战值失败：" + response, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::LOGIN, username, "网络获取挑战值失败：" + response, "127.0.0.1");
        return generateLocalChallenge();
    }
    
    std::vector<std::string> tokens = NetworkManager::ParseResponse(response);

    if (tokens.size() >= 3 && tokens[0] == "CHALLENGES") {
        try {
            // 添加详细的调试日志
            std::string debugInfo = "========== 解析挑战值调试 ==========\n";
            debugInfo += "原始响应: " + response + "\n";
            debugInfo += "tokens数量: " + std::to_string(tokens.size()) + "\n";
            
            if (tokens.size() >= 1) debugInfo += "tokens[0]: [" + tokens[0] + "]\n";
            if (tokens.size() >= 2) debugInfo += "tokens[1]: [" + tokens[1] + "]\n";
            if (tokens.size() >= 3) debugInfo += "tokens[2]: [" + tokens[2] + "]\n";
            
            DebugOutput(debugInfo.c_str());
            
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, 
                    "DEBUG: 原始响应=" + response, "127.0.0.1");
                logManager->AddLogEntry(LogType::LOGIN, username, 
                    "DEBUG: tokens.size()=" + std::to_string(tokens.size()), "127.0.0.1");
                if (tokens.size() >= 1) logManager->AddLogEntry(LogType::LOGIN, username, "DEBUG: tokens[0]=" + tokens[0], "127.0.0.1");
                if (tokens.size() >= 2) logManager->AddLogEntry(LogType::LOGIN, username, "DEBUG: tokens[1]=" + tokens[1], "127.0.0.1");
                if (tokens.size() >= 3) logManager->AddLogEntry(LogType::LOGIN, username, "DEBUG: tokens[2]=" + tokens[2], "127.0.0.1");
            }
            
            // 验证tokens[1]是否为有效数字字符串
            if (tokens[1].empty() || tokens[1].find_first_not_of("0123456789-") != std::string::npos) {
                std::string errorMsg = "tokens[1]不是有效的数字: [" + tokens[1] + "]";
                DebugOutput(errorMsg.c_str());
                throw std::invalid_argument(errorMsg);
            }
            
            challengeN = std::stoi(tokens[1]);
            challengeR = tokens[2];
            
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, 
                    "DEBUG: 成功解析 N=" + std::to_string(challengeN) + ", R长度=" + std::to_string(challengeR.length()), 
                    "127.0.0.1");
            }
            
            // 验证挑战值的有效性（允许N=1到9999，因为登录后N会递减）
            if (challengeN < 1 || challengeN > 9999 || challengeR.length() < 16) {
                if (logManager) {
                    logManager->AddLogEntry(LogType::LOGIN, username, 
                        "DEBUG: 挑战值验证失败 - N=" + std::to_string(challengeN) + 
                        " (有效范围1-9999), R长度=" + std::to_string(challengeR.length()) + 
                        " (最少16)", "127.0.0.1");
                }
                throw std::invalid_argument("无效的挑战值格式");
            }
            
            // 记录日志：获取登录挑战值成功
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, "获取登录挑战值成功", "127.0.0.1");
            }
            SaveLogToDatabase(LogType::LOGIN, username, "获取登录挑战值成功", "127.0.0.1");
            return true;
        }
        catch (const std::invalid_argument& e) {
            // 记录日志：挑战值格式无效
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, 
                    std::string("获取登录挑战值失败：") + e.what(), "127.0.0.1");
            }
            SaveLogToDatabase(LogType::LOGIN, username, 
                std::string("获取登录挑战值失败：") + e.what(), "127.0.0.1");
            // 🔴 不再 fallback 到本地生成，直接返回失败
            return false;
        }
        catch (const std::exception& e) {
            // 记录日志：解析挑战值失败
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, 
                    std::string("获取登录挑战值失败：解析数据异常 - ") + e.what(), "127.0.0.1");
            }
            SaveLogToDatabase(LogType::LOGIN, username, 
                std::string("获取登录挑战值失败：解析数据异常 - ") + e.what(), "127.0.0.1");
            // 🔴 不再 fallback 到本地生成，直接返回失败
            return false;
        }
    }
    
    // 网络获取失败，直接返回失败（不再fallback到本地生成）
    if (logManager) {
        logManager->AddLogEntry(LogType::LOGIN, username, 
            "获取登录挑战值失败：服务器响应无效", "127.0.0.1");
    }
    SaveLogToDatabase(LogType::LOGIN, username, 
        "获取登录挑战值失败：服务器响应无效", "127.0.0.1");
    return false;
}

bool UserManager::ProcessNetworkLogin(const std::string& username, const std::string& hashedPassword, const std::string& challengeR, UserType& userType)
{
    m_lastNetworkLoginFailureCode.clear();
    std::string request = "LOGIN|" + username + "|" + hashedPassword + "|" + challengeR + "\n\n";
    std::string response = m_networkManager.SendRequestWithRetry(request);
    std::vector<std::string> tokens = NetworkManager::ParseResponse(response);

    if (tokens.size() >= 2) {
        if (tokens[0] == "SUCCESS") {
            // 默认用户类型为普通用户
            userType = UserType::NORMAL_USER;
            
            // 处理不同的成功响应
            if (tokens.size() >= 2) {
                if (tokens[1] == "MUST_CHANGE_PASSWORD") {
                    // 🔐 N耗尽，必须修改密码
                    std::string logDetails = "网络登录成功，但N值已耗尽，必须修改密码以重置哈希链";
                    if (logManager) {
                        logManager->AddLogEntry(LogType::LOGIN, username, logDetails, "127.0.0.1");
                    }
                    SaveLogToDatabase(LogType::LOGIN, username, logDetails, "127.0.0.1");
                    
                    // 解析用户类型
                    if (tokens.size() >= 3) {
                        try {
                            int typeValue = std::stoi(tokens[2]);
                            userType = static_cast<UserType>(typeValue);
                        } catch (const std::exception&) {
                            userType = UserType::NORMAL_USER;
                        }
                    }
                    
                    // ⚠️ 设置强制修改密码标志
                    m_mustChangePassword = true;
                    m_mustChangePasswordUser = username;
                    
                    return true;  // 登录成功，但UI需要检测并强制修改密码
                }
                else if (tokens[1] == "REFRESH") {
                    // 处理刷新挑战值的情况（这个分支现在应该不会被触发了）
                    std::string logDetails = "网络登录成功，需要刷新挑战值";
                    if (logManager) {
                        logManager->AddLogEntry(LogType::LOGIN, username, logDetails, "127.0.0.1");
                    }
                    SaveLogToDatabase(LogType::LOGIN, username, logDetails, "127.0.0.1");
                    
                    // 检查是否有新的N和R值
                    if (tokens.size() >= 4) {
                        try {
                            // 获取新的N和R值
                            int newN = std::stoi(tokens[2]);
                            std::string newR = tokens[3];
                             
                            // 更新用户的挑战值
                            UpdateUserChallenge(username, newN, newR);
                             
                            logDetails = "成功更新用户挑战值，新的N: " + std::to_string(newN);
                            if (logManager) {
                                logManager->AddLogEntry(LogType::LOGIN, username, logDetails, "127.0.0.1");
                            }
                        } catch (const std::exception&) {
                            // 记录解析失败日志
                            std::string errorMsg = "解析新挑战值失败";
                            if (logManager) {
                                logManager->AddLogEntry(LogType::LOGIN, username, errorMsg, "127.0.0.1");
                            }
                        }
                    }
                }
                else if (tokens[1] == "OK")
                {
                    // 登录成功！这次发出去的 hashedPassword 就是服务器验证通过的哈希
                    // 直接使用当前哈希值，不需要再哈希一次

                    // 🔧 关键修复：解析用户类型（如果服务器返回了的话）
                    if (tokens.size() >= 3) {
                        try {
                            int typeValue = std::stoi(tokens[2]);
                            userType = static_cast<UserType>(typeValue);
                        } catch (const std::exception&) {
                            // 如果解析失败，保持默认值
                            userType = UserType::NORMAL_USER;
                        }
                    }

                    // 🔧 关键修复：不要在客户端管理 challengeN！
                    // N 和 R 应该完全由服务器管理，客户端每次登录都从服务器获取
                    // 保存当前哈希供下次登录使用（只在内存中，不持久化）
                    int userIndex = FindUser(username);
                    if (userIndex != -1)
                    {
                        users[userIndex].nextHashToSend = hashedPassword;  // 直接使用当前哈希值
                        // 注意：不再本地递减 challengeN，由服务器管理

                        // 🔧 关键修复：不要保存到数据库！
                        // 避免覆盖服务器刚更新的 N 值
                        // if (m_bConnected) SaveUsersToDatabase();
                        // else SaveUsersToFile();
                    }

                    std::string logDetails = "网络登录成功，N由服务器管理，用户类型：" + GetUserTypeString(userType);
                    if (logManager) logManager->AddLogEntry(LogType::LOGIN, username, logDetails, "127.0.0.1");
                    SaveLogToDatabase(LogType::LOGIN, username, logDetails, "127.0.0.1");
                }
                else {
                    // 尝试解析为用户类型
                    try {
                        int typeValue = std::stoi(tokens[1]);
                        userType = static_cast<UserType>(typeValue);
                    } catch (const std::exception&) {
                        // 如果解析失败，保持默认值
                        userType = UserType::NORMAL_USER;
                    }
                    
                    std::string logDetails = "网络登录成功，用户类型：" + GetUserTypeString(userType);
                    if (logManager) {
                        logManager->AddLogEntry(LogType::LOGIN, username, logDetails, "127.0.0.1");
                    }
                    SaveLogToDatabase(LogType::LOGIN, username, logDetails, "127.0.0.1");
                }
            }
            
            return true;
        }
        else if (tokens[0] == "INVALID") {
            // 处理无效响应（如token无效）
            std::string errorMsg = "网络登录失败：无效的凭据或令牌";
            if (tokens.size() >= 2) {
                errorMsg += " (" + tokens[1] + ")";
            }
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, errorMsg, "127.0.0.1");
            }
            SaveLogToDatabase(LogType::LOGIN, username, errorMsg, "127.0.0.1");
        }
        else if (tokens[0] == "FAILED") {
            // 处理登录失败情况
            if (tokens.size() >= 2) {
                m_lastNetworkLoginFailureCode = tokens[1];
            }

            if (tokens.size() >= 2 && tokens[1] == "MUST_CHANGE_PASSWORD") {
                std::string errorMsg = "登录拒绝：密码已过期，需要修改密码";
                if (logManager) {
                    logManager->AddLogEntry(LogType::LOGIN, username, errorMsg, "127.0.0.1");
                }
                SaveLogToDatabase(LogType::LOGIN, username, errorMsg, "127.0.0.1");
                m_mustChangePassword = true;
                m_mustChangePasswordUser = username;
            } else if (tokens.size() >= 2 && tokens[1] == "LOCKED") {
                std::string errorMsg = "登录拒绝：账户已锁定，请联系管理员";
                if (logManager) {
                    logManager->AddLogEntry(LogType::LOGIN, username, errorMsg, "127.0.0.1");
                }
                SaveLogToDatabase(LogType::LOGIN, username, errorMsg, "127.0.0.1");
            } else if (tokens.size() >= 2 && tokens[1] == "INACTIVE_ACCOUNT") {
                std::string errorMsg = "登录拒绝：账户因长期未活动被禁止登录";
                if (logManager) {
                    logManager->AddLogEntry(LogType::LOGIN, username, errorMsg, "127.0.0.1");
                }
                SaveLogToDatabase(LogType::LOGIN, username, errorMsg, "127.0.0.1");
            } else {
                std::string errorMsg = "网络登录失败：密码错误";
                if (tokens.size() >= 2) {
                    errorMsg += " (" + tokens[1] + ")";
                }
                if (logManager) {
                    logManager->AddLogEntry(LogType::LOGIN, username, errorMsg, "127.0.0.1");
                }
                SaveLogToDatabase(LogType::LOGIN, username, errorMsg, "127.0.0.1");
            }
        }
        else {
            // 记录日志：网络登录失败
            std::string errorMsg = "网络登录失败：服务器拒绝访问";
            if (tokens.size() >= 2) {
                errorMsg += " (" + tokens[1] + ")";
            }
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username, errorMsg, "127.0.0.1");
            }
            SaveLogToDatabase(LogType::LOGIN, username, errorMsg, "127.0.0.1");
        }
    }
    // 记录日志：网络登录失败
    if (logManager) {
        logManager->AddLogEntry(LogType::LOGIN, username, "网络登录失败：服务器返回无效响应", "127.0.0.1");
    }
    SaveLogToDatabase(LogType::LOGIN, username, "网络登录失败：服务器返回无效响应", "127.0.0.1");
    return false;
}



// 获取挑战值的网络处理函数
bool UserManager::ProcessNetworkGetChallenges(const std::string& username,
    const std::string& email,
    const std::string& phone,   // 移除password参数
    int& challengeN,
    std::string& challengeR)
{
    // 首先在本地检查用户名是否存在
    if (IsUsernameExists(username)) {
        return false;
    }

    // 检查网络状态并进行相应处理
    if (!m_useNetwork) {
        // 网络模式已禁用，使用本地生成的挑战值
        auto result = CheckUsernameAndGenerateChallenges(username);
        if (!result.first) {
            return false;
        }
        challengeN = result.second.first;
        challengeR = result.second.second;
        return true;
    }

    if (!m_networkManager.IsConnected()) {
        // 未连接到服务器，尝试重连
        if (!m_networkManager.Reconnect()) {
            // 重连失败，使用本地生成的挑战值
            auto result = CheckUsernameAndGenerateChallenges(username);
            if (!result.first) {
                return false;
            }
            challengeN = result.second.first;
            challengeR = result.second.second;
            return true;
        }
    }

    // 构建正确的注册检查请求（不包含密码）
    std::string request = "REGISTER_CHECK|" + username + "|" + email;
    if (!phone.empty()) {
        request += "|" + phone;
    }
    request += "\n\n";  // 使用\n\n作为结束符

    std::string response = m_networkManager.SendRequestWithRetry(request);

    // 检查响应是否为空
    if (response.empty()) {
        // 网络请求失败，使用本地生成的挑战值
        auto result = CheckUsernameAndGenerateChallenges(username);
        if (!result.first) {
            return false;
        }
        challengeN = result.second.first;
        challengeR = result.second.second;
        return true;
    }

    // 解析响应
    std::vector<std::string> tokens = NetworkManager::ParseResponse(response);
    if (tokens.size() >= 3 && tokens[0] == "REGISTER_CHALLENGE") {
        try {
            challengeN = std::stoi(tokens[1]);
            challengeR = tokens[2];

            // 记录日志：获取注册挑战值成功
            if (logManager) {
                logManager->AddLogEntry(LogType::REGISTER, username, "获取注册挑战值成功", "127.0.0.1");
            }
            SaveLogToDatabase(LogType::REGISTER, username, "获取注册挑战值成功", "127.0.0.1");
            return true;
        }
        catch (const std::exception&) {
            // 记录日志：解析挑战值失败
            if (logManager) {
                logManager->AddLogEntry(LogType::REGISTER, username, "获取注册挑战值失败：解析数据失败", "127.0.0.1");
            }
            SaveLogToDatabase(LogType::REGISTER, username, "获取注册挑战值失败：解析数据失败", "127.0.0.1");
        }
    }
    else if (tokens.size() >= 2 && tokens[0] == "INVALID") {
        // 用户名、邮箱或手机号已被使用
        if (logManager) {
            logManager->AddLogEntry(LogType::REGISTER, username, "注册失败：用户名、邮箱或手机号已被使用", "127.0.0.1");
        }
        SaveLogToDatabase(LogType::REGISTER, username, "注册失败：用户名、邮箱或手机号已被使用", "127.0.0.1");
        return false;
    }

    // 网络获取失败，使用本地生成的挑战值作为后备
    auto result = CheckUsernameAndGenerateChallenges(username);
    if (!result.first) {
        return false;
    }
    challengeN = result.second.first;
    challengeR = result.second.second;
    return true;
}

bool UserManager::ProcessNetworkForgotPassword(const std::string& username, const std::string& email, const std::string& newPassword)
{
    // 直接使用客户端已经哈希的新密码
    std::string request = "FORGOT_PASSWORD|" + username + "|" + email + "|" + newPassword;

    std::string response = m_networkManager.SendRequestWithRetry(request);
    std::vector<std::string> tokens = NetworkManager::ParseResponse(response);

    bool success = (tokens.size() >= 2 && tokens[0] == "SUCCESS");
    
    // 记录日志：通过邮箱重置密码
    if (success) {
        std::string successMsg = "通过邮箱重置密码成功";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, successMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, successMsg, "127.0.0.1");
    } else {
        std::string errorMsg = "通过邮箱重置密码失败：服务器拒绝操作";
        if (tokens.size() >= 2) {
            errorMsg += " (" + tokens[1] + ")";
        }
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, errorMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, errorMsg, "127.0.0.1");
    }
    
    return success;
}

bool UserManager::ProcessNetworkForgotByPhone(const std::string& username, const std::string& phone, const std::string& newPassword)
{
    // 直接使用客户端已经哈希的新密码
    std::string request = "FORGOT_PHONE|" + username + "|" + phone + "|" + newPassword;

    std::string response = m_networkManager.SendRequestWithRetry(request);
    std::vector<std::string> tokens = NetworkManager::ParseResponse(response);

    bool success = (tokens.size() >= 2 && tokens[0] == "SUCCESS");
    
    // 记录日志：通过手机号重置密码
    if (success) {
        std::string successMsg = "通过手机号重置密码成功";
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, successMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, successMsg, "127.0.0.1");
    } else {
        std::string errorMsg = "通过手机号重置密码失败：服务器拒绝操作";
        if (tokens.size() >= 2) {
            errorMsg += " (" + tokens[1] + ")";
        }
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username, errorMsg, "127.0.0.1");
        }
        SaveLogToDatabase(LogType::FORGOT_PASSWORD, username, errorMsg, "127.0.0.1");
    }
    return success;
}

// 密保问题相关方法 - 文件存储实现
bool UserManager::SetSecurityQuestions(const std::string& username,
    const std::vector<std::pair<std::string, std::string>>& questions) {

#ifdef _DEBUG
    CString debugMsg;
    debugMsg.Format(_T("SetSecurityQuestions 开始 - 用户: %s, 使用文件存储"), CString(username.c_str()));
    OutputDebugString(debugMsg);
#endif

    if (questions.size() != 3) {
#ifdef _DEBUG
        CString debugMsg;
        debugMsg.Format(_T("SetSecurityQuestions 失败：问题数量错误，当前=%d，期望=3"), (int)questions.size());
        OutputDebugString(debugMsg);
#endif
        return false;
    }

    // 检查用户是否存在
    int userIndex = FindUser(username);
#ifdef _DEBUG
    {
        CString debugMsg;
        debugMsg.Format(_T("SetSecurityQuestions 查找用户结果: %d"), userIndex);
        OutputDebugString(debugMsg);
    }
#endif
    if (userIndex == -1) {
#ifdef _DEBUG
        CString debugMsg;
        debugMsg.Format(_T("SetSecurityQuestions 失败：用户不存在: %s"), CString(username.c_str()));
        OutputDebugString(debugMsg);
#endif
        return false;
    }

    // 验证问题和答案都不为空
    for (size_t i = 0; i < questions.size(); ++i) {
        const auto& qa = questions[i];
#ifdef _DEBUG
        {
            CString debugMsg;
            debugMsg.Format(_T("SetSecurityQuestions 检查第%u组: questionLen=%d, answerLen=%d"),
                (unsigned)(i + 1), (int)qa.first.length(), (int)qa.second.length());
            OutputDebugString(debugMsg);
        }
#endif
        if (qa.first.empty() || qa.second.empty()) {
#ifdef _DEBUG
            CString debugMsg;
            debugMsg.Format(_T("SetSecurityQuestions 失败：第%u组问题或答案为空"), (unsigned)(i + 1));
            OutputDebugString(debugMsg);
#endif
            return false;
        }
    }

    bool result = SaveSecurityQuestionsToFile(username, questions);
#ifdef _DEBUG
    {
        CString debugMsg;
        debugMsg.Format(_T("SetSecurityQuestions 结束：保存结果=%d"), result);
        OutputDebugString(debugMsg);
    }
#endif
    return result;
}

bool UserManager::SaveSecurityQuestionsToFile(const std::string& username,
    const std::vector<std::pair<std::string, std::string>>& questions) {

    // 读取现有的所有密保问题
    std::map<std::string, std::vector<SecurityQuestion>> allQuestions;

    // 先读取现有文件
    std::ifstream inFile(m_securityQuestionsFileName, std::ios::binary);
    if (inFile.is_open()) {
        std::string line;
        while (std::getline(inFile, line)) {
            if (line.empty()) continue;

            std::istringstream iss(line);
            std::string storedUsername, question, hashedAnswer;
            int order;

            if (std::getline(iss, storedUsername, '|') &&
                std::getline(iss, question, '|') &&
                std::getline(iss, hashedAnswer, '|') &&
                (iss >> order)) {

                SecurityQuestion sq;
                sq.username = storedUsername;
                sq.question = question;
                sq.answer = hashedAnswer;  // 已经是哈希值
                sq.questionOrder = order;

                allQuestions[storedUsername].push_back(sq);
            }
        }
        inFile.close();
    }

    // 删除该用户现有的密保问题
    allQuestions.erase(username);

    // 添加新的密保问题（对答案进行哈希）
    for (int i = 0; i < questions.size(); i++) {
        SecurityQuestion sq;
        sq.username = username;
        sq.question = questions[i].first;
        // 🔐 关键修改：对答案进行哈希存储
        sq.answer = HashSecurityAnswer(questions[i].second, username);
        sq.questionOrder = i + 1;

        allQuestions[username].push_back(sq);
    }

    // 写回文件
    std::ofstream outFile(m_securityQuestionsFileName, std::ios::binary | std::ios::trunc);
    if (!outFile.is_open()) {
#ifdef _DEBUG
        OutputDebugString(_T("错误：无法打开密保问题文件进行写入"));
#endif
        return false;
    }

    for (const auto& userQuestions : allQuestions) {
        for (const auto& sq : userQuestions.second) {
            outFile << sq.username << "|"
                << sq.question << "|"
                << sq.answer << "|"  // 现在存储的是哈希值
                << sq.questionOrder << "\n";
        }
    }

    outFile.close();

#ifdef _DEBUG
    CString debugMsg;
    debugMsg.Format(_T("密保问题保存到文件成功 - 用户: %s (答案已哈希)"), CString(username.c_str()));
    OutputDebugString(debugMsg);
#endif

    return true;
}

std::vector<SecurityQuestion> UserManager::LoadSecurityQuestionsFromFile(const std::string& username) {
    std::vector<SecurityQuestion> questions;

#ifdef _DEBUG
    CString debugMsg;
    debugMsg.Format(_T("从文件加载密保问题 - 用户: %s"), CString(username.c_str()));
    OutputDebugString(debugMsg);
#endif

    std::ifstream file(m_securityQuestionsFileName, std::ios::binary);
    if (!file.is_open()) {
#ifdef _DEBUG
        OutputDebugString(_T("密保问题文件不存在或无法打开"));
#endif
        return questions;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) continue;

        std::istringstream iss(line);
        std::string storedUsername, question, hashedAnswer;
        std::string orderStr;

        if (std::getline(iss, storedUsername, '|') &&
            std::getline(iss, question, '|') &&
            std::getline(iss, hashedAnswer, '|') &&
            std::getline(iss, orderStr)) {

            if (storedUsername == username) {
                SecurityQuestion sq;
                sq.username = storedUsername;
                sq.question = question;
                sq.answer = hashedAnswer;  // 加载的是哈希值
                sq.questionOrder = std::stoi(orderStr);

                questions.push_back(sq);
            }
        }
    }

    file.close();

    // 按问题顺序排序
    std::sort(questions.begin(), questions.end(),
        [](const SecurityQuestion& a, const SecurityQuestion& b) {
            return a.questionOrder < b.questionOrder;
        });

#ifdef _DEBUG
    debugMsg.Format(_T("从文件加载到 %d 个密保问题"), questions.size());
    OutputDebugString(debugMsg);
#endif

    return questions;
}
bool UserManager::DeleteSecurityQuestionsFromFile(const std::string& username) {
    // 读取所有用户的密保问题
    std::map<std::string, std::vector<SecurityQuestion>> allQuestions;

    std::ifstream inFile(m_securityQuestionsFileName, std::ios::binary);
    if (inFile.is_open()) {
        std::string line;
        while (std::getline(inFile, line)) {
            if (line.empty()) continue;

            std::istringstream iss(line);
            std::string storedUsername, question, hashedAnswer;
            std::string orderStr;

            if (std::getline(iss, storedUsername, '|') &&
                std::getline(iss, question, '|') &&
                std::getline(iss, hashedAnswer, '|') &&
                std::getline(iss, orderStr)) {

                if (storedUsername != username) { // 只保留其他用户的数据
                    SecurityQuestion sq;
                    sq.username = storedUsername;
                    sq.question = question;
                    sq.answer = hashedAnswer;  // 保持哈希值
                    sq.questionOrder = std::stoi(orderStr);

                    allQuestions[storedUsername].push_back(sq);
                }
            }
        }
        inFile.close();
    }

    // 写回文件（不包含要删除的用户）
    std::ofstream outFile(m_securityQuestionsFileName, std::ios::binary | std::ios::trunc);
    if (!outFile.is_open()) {
        return false;
    }

    for (const auto& userQuestions : allQuestions) {
        for (const auto& sq : userQuestions.second) {
            outFile << sq.username << "|"
                << sq.question << "|"
                << sq.answer << "|"  // 哈希值
                << sq.questionOrder << "\n";
        }
    }

    outFile.close();

#ifdef _DEBUG
    CString debugMsg;
    debugMsg.Format(_T("从文件删除密保问题成功 - 用户: %s"), CString(username.c_str()));
    OutputDebugString(debugMsg);
#endif

    return true;
}

std::vector<SecurityQuestion> UserManager::GetSecurityQuestions(const std::string& username) {
    return LoadSecurityQuestionsFromFile(username);
}

bool UserManager::HasSecurityQuestions(const std::string& username) {
    auto questions = LoadSecurityQuestionsFromFile(username);
    return questions.size() == 3;
}

bool UserManager::VerifySecurityQuestions(const std::string& username,
    const std::vector<std::string>& answers) {

    if (answers.size() != 3) {
        return false;
    }

    auto questions = LoadSecurityQuestionsFromFile(username);
    if (questions.size() != 3) {
        return false;
    }

    // 🔐 关键修改：验证哈希后的答案
    for (int i = 0; i < 3; i++) {
        // 对用户输入的答案进行哈希
        std::string hashedUserAnswer = HashSecurityAnswer(answers[i], username);

        // 比较哈希值
        if (questions[i].answer != hashedUserAnswer) {
            return false;
        }
    }

    return true;
}



bool UserManager::ResetPasswordBySecurityQuestions(const std::string& username, const std::vector<std::string>& answers, const std::string& newPassword) {

    // 首先验证密保问题答案（现在验证的是哈希值）
    if (!VerifySecurityQuestions(username, answers)) {
        if (logManager) {
            logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username,
                "通过密保问题重置密码失败：答案不正确", "127.0.0.1");
        }
        return false;
    }

    // 验证新密码
    if (newPassword.empty()) {
        return false;
    }

    // 更新密码
    int index = FindUser(username);
    if (index == -1) {
        return false;
    }

    // 根据用户的哈希类型选择适当的哈希方法
    std::string hashedPassword;
    if (users[index].useMultipleHash) {
        hashedPassword = HashPasswordMultiple(newPassword, users[index].challengeR, users[index].challengeN);
        // 只有多重哈希用户才更新挑战值
        users[index].challengeN = 1000; // 默认迭代次数
        
        // 生成32位随机字符串作为challengeR
        std::string randomStr;
        const std::string charset = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        std::random_device rd;
        std::mt19937 generator(rd());
        std::uniform_int_distribution<> distribution(0, charset.size() - 1);
        for (int i = 0; i < 32; ++i) {
            randomStr += charset[distribution(generator)];
        }
        users[index].challengeR = randomStr;
    } else {
        hashedPassword = HashPassword(newPassword);
    }
    users[index].password = hashedPassword;

    // 保存到文件或数据库
    bool success = false;
    if (m_bConnected) {
        success = SaveUsersToDatabase();
    }
    else {
        success = SaveUsersToFile();
    }

    // 记录日志
    if (success && logManager) {
        logManager->AddLogEntry(LogType::FORGOT_PASSWORD, username,
            "通过密保问题重置密码成功", "127.0.0.1");
    }

    return success;
}
bool UserManager::DeleteSecurityQuestions(const std::string& username) {
    return DeleteSecurityQuestionsFromFile(username);
}
std::string UserManager::HashSecurityAnswer(const std::string& answer, const std::string& username) {
    // 对答案进行加盐哈希，使用用户名作为盐值的一部分
    std::string saltedAnswer = "SECURITY_ANSWER_SALT_" + username + "_" + answer;
    return HashPassword(saltedAnswer);  // 复用现有的密码哈希函数
}
bool UserManager::IsEmailExists(const std::string& email) {
    if (email.empty()) return false;

    for (const auto& user : users) {
        if (!user.email.empty() && user.email == email) {
            return true;
        }
    }
    return false;
}

bool UserManager::IsPhoneExists(const std::string& phone) {
    if (phone.empty()) return false;

    for (const auto& user : users) {
        if (!user.phone.empty() && user.phone == phone) {
            return true;
        }
    }
    return false;
}

std::string UserManager::FindUsernameByEmail(const std::string& email) {
    for (const auto& user : users) {
        if (user.email == email) {
            return user.username;
        }
    }
    return "";
}

std::string UserManager::FindUsernameByPhone(const std::string& phone) {
    for (const auto& user : users) {
        if (user.phone == phone) {
            return user.username;
        }
    }
    return "";
}
bool UserManager::IsUserLocked(const std::string& username) {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, "用户不存在，锁定检查返回false", "127.0.0.1");
        }
        return false; // 用户不存在，不算锁定
    }

    UserInfo& user = users[userIndex]; // 修改为非const引用，以便修改用户信息
    // 使用time_t获取当前时间，与设置锁定时间保持一致
    time_t now = time(nullptr);

    // 记录锁定检查信息
    if (logManager) {
        std::string lockoutInfo = "锁定检查: 失败次数=" + std::to_string(user.failedLoginAttempts);
        lockoutInfo += ", 锁定结束时间=" + user.lockoutEndTime;
        logManager->AddLogEntry(LogType::LOGIN, username, lockoutInfo, "127.0.0.1");
    }

    // 检查锁定结束时间
    if (!user.lockoutEndTime.empty()) {
        // 将锁定结束时间字符串转换为时间戳
        struct tm lockout_tm = {};
        // 使用Windows API替代strptime
        int parseResult = sscanf(user.lockoutEndTime.c_str(), "%d-%d-%d %d:%d:%d", 
               &lockout_tm.tm_year, &lockout_tm.tm_mon, &lockout_tm.tm_mday,
               &lockout_tm.tm_hour, &lockout_tm.tm_min, &lockout_tm.tm_sec);
        
        // 记录解析结果
        if (logManager && parseResult != 6) {
            logManager->AddLogEntry(LogType::LOGIN, username, "锁定时间解析失败，格式错误", "127.0.0.1");
        }
        
        // 调整时间值
        lockout_tm.tm_year -= 1900; // 年份从1900开始
        lockout_tm.tm_mon -= 1;     // 月份从0开始
        time_t lockout_end = mktime(&lockout_tm);
        
        // 记录时间比较
        if (logManager) {
            std::string timeCompare = "时间比较: 当前时间=" + std::to_string(now) + ", 锁定结束时间=" + std::to_string(lockout_end);
            logManager->AddLogEntry(LogType::LOGIN, username, timeCompare, "127.0.0.1");
        }
        
        if (now < lockout_end) {
            // 记录锁定状态
            if (logManager) {
                int remainingTime = static_cast<int>(lockout_end - now);
                logManager->AddLogEntry(LogType::LOGIN, username, 
                    "用户处于锁定状态，剩余时间=" + std::to_string(remainingTime) + "秒", "127.0.0.1");
            }
            return true; // 用户仍处于锁定状态
        }
        else {
            // 锁定时间已过，重置锁定信息
            user.failedLoginAttempts = 0;
            user.lockoutStartTime = "";
            user.lockoutEndTime = "";

            // 记录锁定解除日志
            if (logManager) {
                logManager->AddLogEntry(LogType::LOGIN, username,
                    "账户锁定时间已过，自动解除锁定", "127.0.0.1");
            }

            // 保存重置后的状态
            if (m_bConnected) {
                SaveUsersToDatabase();
            }
            else {
                SaveUsersToFile();
            }
            
            // 锁定已解除，返回false
            return false;
        }
    }
    
    // 如果没有锁定记录或锁定已解除，返回false
    return false;
}

bool UserManager::UnlockUser(const std::string& username) {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        return false; // 用户不存在
    }

    UserInfo& user = users[userIndex];
    
    // 重置失败次数和锁定时间
    user.failedLoginAttempts = 0;
    user.lockoutStartTime = "";
    user.lockoutEndTime = "";

    // 记录管理员手动解锁日志
    if (logManager) {
        logManager->AddLogEntry(LogType::ADMIN_ACCESS, "admin", 
            "管理员手动解锁用户账户: " + username, "127.0.0.1");
    }

    // 保存更新后的用户信息
    if (m_bConnected) {
        return SaveUsersToDatabase();
    }
    else {
        return SaveUsersToFile();
    }
    
    return true;
}

bool UserManager::AdminUnlockUser(const std::string& username, const std::string& requestUser)
{
    if (m_useNetwork)
    {
        std::string request = "ADMIN_UNLOCK_USER|" + username + "|" + requestUser + "\n\n";
        std::string response = m_networkManager.SendRequestWithRetry(request);
        auto tokens = NetworkManager::ParseResponse(response);
        if (!tokens.empty() && tokens[0] == "SUCCESS")
        {
            LoadUsersFromDatabase();
            return true;
        }
        return false;
    }

    return UnlockUser(username);
}
bool UserManager::CheckPasswordComplexity(const std::string& password) {
    // 检查密码长度
    if (password.length() < 8) {
        return false;
    }

    bool hasUpper = false;    // 大写字母
    bool hasLower = false;    // 小写字母  
    bool hasDigit = false;    // 数字
    bool hasSpecial = false;  // 特殊符号

    // 定义允许的特殊字符
    const std::string specialChars = "!@#$%^&*";

    // 分析密码特征
    for (char c : password) {
        if (std::isupper((unsigned char)c)) {
            hasUpper = true;
        }
        else if (std::islower((unsigned char)c)) {
            hasLower = true;
        }
        else if (std::isdigit((unsigned char)c)) {
            hasDigit = true;
        }
        else if (specialChars.find(c) != std::string::npos) {
            hasSpecial = true;
        }
    }

    // 计算字符类型数量
    int charTypeCount = 0;
    if (hasUpper || hasLower) charTypeCount++; // 字母算一种
    if (hasDigit) charTypeCount++;
    if (hasSpecial) charTypeCount++;

    // 检查禁止的纯类型密码
    if (charTypeCount == 1) {
        // 纯数字、纯字母或纯符号
        return false;
    }

    // 要求至少包含2种字符类型
    return charTypeCount >= 2;
}

std::string UserManager::GetPasswordComplexityRules() {
    std::string rules = "密码必须满足以下要求：\n";
    rules += "• 长度至少8位\n";
    rules += "• 必须包含至少2种字符类型组合：\n";
    rules += "  - 字母（大小写均可）\n";
    rules += "  - 数字（0-9）\n";
    rules += "  - 特殊符号（!@#$%^&*）\n";
    rules += "• 禁止以下组合：\n";
    rules += "  - 纯数字（如：12345678）\n";
    rules += "  - 纯字母（如：abcdefgh）\n";
    rules += "  - 纯符号（如：!@#$%^&*）\n";
    rules += "• 推荐使用3种字符类型组合更安全";
    return rules;
}

bool UserManager::UpdateUserInfo(const std::string& username, std::function<void(UserInfo&)> updateFunc) {
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, "更新用户信息失败：用户不存在", "127.0.0.1");
        }
        return false; // 用户不存在
    }

    // 执行更新函数
    updateFunc(users[userIndex]);

    // 记录更新日志
    if (logManager) {
        logManager->AddLogEntry(LogType::LOGIN, username, "用户信息更新成功", "127.0.0.1");
    }

    // 保存更新后的用户信息
    if (m_bConnected) {
        return SaveUsersToDatabase();
    }
    else {
        return SaveUsersToFile();
    }

    return true;
}

// 更新用户的挑战值
bool UserManager::UpdateUserChallenge(const std::string& username, int newN, const std::string& newR) {
    // 查找用户
    int userIndex = FindUser(username);
    if (userIndex == -1) {
        // 用户不存在，记录错误日志
        if (logManager) {
            logManager->AddLogEntry(LogType::LOGIN, username, "更新挑战值失败：用户不存在", "127.0.0.1");
        }
        return false;
    }
    
    // 更新用户的挑战值
    users[userIndex].challengeN = newN;
    users[userIndex].challengeR = newR;
    
    // 记录更新日志
    if (logManager) {
        logManager->AddLogEntry(LogType::LOGIN, username, 
            "更新用户挑战值成功，N=" + std::to_string(newN) + ", R=" + newR, 
            "127.0.0.1");
    }
    
    // 保存用户数据到文件或数据库
    if (m_bConnected) {
        return SaveUsersToDatabase();
    } else {
        return SaveUsersToFile();
    }
   
}
std::string UserManager::HashNTimes(const std::string& input, int times)
{
    if (times <= 0) return input;

    // 添加调试
    std::cout << "[HashNTimes] 输入字符串: " << input << std::endl;
    std::cout << "[HashNTimes] 请求迭代次数: " << times << std::endl;

    std::string result = input;
    for (int i = 0; i < times; ++i)
    {
        // 🔧 关键修复：直接调用单次哈希函数 HashPassword
        // 不要使用 HashPasswordMultiple(result, "", 1)，因为那会加上 salt=""
        result = HashPassword(result);

        // 输出前几次迭代
        if (i < 3) {
            std::cout << "[HashNTimes] 迭代 " << (i + 1) << ": " << result << std::endl;
        }
        else if (i == 3) {
            std::cout << "[HashNTimes] ..." << std::endl;
        }
        else if (i == times - 1) {
            std::cout << "[HashNTimes] 迭代 " << times << ": " << result << std::endl;
        }
    }

    std::cout << "[HashNTimes] 最终结果: " << result << std::endl;
    return result;
}
bool UserManager::ProcessNetworkRegisterFinal(const std::string& username,
    const std::string& hash1000Times)
{
    if (!m_networkManager.IsConnected() && m_useNetwork) {
        if (logManager) {
            logManager->AddLogEntry(LogType::REGISTER, username, "离线模式注册成功", "127.0.0.1");
        }
        return true;
    }

    std::string request = "REGISTER_FINAL|" + username + "|" + hash1000Times + "\n";
    std::string response = m_networkManager.SendRequestWithRetry(request, 3);

    // 【关键调试】一定要看这行日志！！！
    if (logManager) {
        std::string logMsg = "最终注册收到原始响应（长度=" + std::to_string(response.length()) + "): [";
        for (char c : response) {
            if (c == '\n') logMsg += "\\n";
            else if (c == '\r') logMsg += "\\r";
            else if (c >= 32) logMsg += c;
            else logMsg += "?";
        }
        logMsg += "]";
        logManager->AddLogEntry(LogType::REGISTER, username, logMsg, "127.0.0.1");
    }

    // ========== 终极无敌判断（只用这一行！）==========
    bool success = (response.find("SUCCESS") != std::string::npos);

    // ===============================================

    if (success) {
        if (logManager) logManager->AddLogEntry(LogType::REGISTER, username, "网络注册成功", "127.0.0.1");
        LoadUsersFromDatabase();
    } else {
        if (logManager) logManager->AddLogEntry(LogType::REGISTER, username, "网络注册失败，完整响应: " + response, "127.0.0.1");
    }

    return success;
}