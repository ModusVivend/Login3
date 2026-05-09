#include "pch.h"
#include "DACClient.h"
#include "NetworkManager.h"
#include <sstream>
#include <algorithm>

// 构造函数
DACClient::DACClient(NetworkManager& networkManager)
    : m_networkManager(networkManager)
    , m_isConnected(false)
{
}

DACClient::~DACClient()
{
}

// 设置当前用户
void DACClient::SetCurrentUser(const std::string& username)
{
    m_currentUser = username;
}

// 发送DAC请求到服务器
std::string DACClient::SendDACRequest(const std::string& command)
{
    if (!m_networkManager.IsConnected())
    {
        DebugOutput("[DAC] 网络未连接\n");
        return "ERROR|NetworkNotConnected\n\n";
    }

    std::string request = command + "\n\n";
    
#ifdef _DEBUG
    std::string debugMsg = "[DAC请求] " + command + "\n";
    DebugOutput(debugMsg.c_str());
#endif

    return m_networkManager.SendRequest(request);
}

// 解析服务器响应
std::vector<std::string> DACClient::ParseResponse(const std::string& response)
{
    std::vector<std::string> tokens;
    std::stringstream ss(response);
    std::string token;

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[DAC] ParseResponse: \"" << response << "\"\n";
    DebugOutput(debugMsg.str().c_str());
#endif

    while (std::getline(ss, token, '|'))
    {
        // 移除换行符
        token.erase(std::remove(token.begin(), token.end(), '\n'), token.end());
        token.erase(std::remove(token.begin(), token.end(), '\r'), token.end());
        
        // 保留所有字段，包括空字符串
        tokens.push_back(token);
#ifdef _DEBUG
        std::ostringstream tokenMsg;
        tokenMsg << "[DAC] Token[" << tokens.size() - 1 << "]: \"" << token << "\" (len=" << token.length() << ")\n";
        DebugOutput(tokenMsg.str().c_str());
#endif
    }

#ifdef _DEBUG
    std::ostringstream countMsg;
    countMsg << "[DAC] 总共解析到 " << tokens.size() << " 个 token\n";
    DebugOutput(countMsg.str().c_str());
#endif

    return tokens;
}

// ========== 资源管理 ==========

bool DACClient::CreateResource(const std::string& resourceId,
                               const std::string& resourceName,
                               ResourceType resourceType)
{
    std::ostringstream oss;
    oss << "DAC_CREATE_RESOURCE|" << resourceId << "|" 
        << resourceName << "|" << static_cast<int>(resourceType) << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    return !tokens.empty() && tokens[0] == "SUCCESS";
}

bool DACClient::DeleteResource(const std::string& resourceId)
{
    std::ostringstream oss;
    oss << "DAC_DELETE_RESOURCE|" << resourceId << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    return !tokens.empty() && tokens[0] == "SUCCESS";
}

ResourceInfo DACClient::GetResourceInfo(const std::string& resourceId)
{
    std::ostringstream oss;
    oss << "DAC_GET_RESOURCE|" << resourceId << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    ResourceInfo info;
    info.resourceId = resourceId;

    // 服务端返回格式: SUCCESS|resourceName|owner|resourceType|isPublic|securityLabel(可选)
    if (tokens.size() >= 5 && tokens[0] == "SUCCESS")
    {
        try
        {
            info.resourceName = tokens[1];
            info.owner = tokens[2];
            
            // 解析 ResourceType，支持字符串和整数两种格式
            if (tokens[3] == "File" || tokens[3] == "0")
                info.resourceType = ResourceType::File;
            else if (tokens[3] == "Database" || tokens[3] == "1")
                info.resourceType = ResourceType::Database;
            else if (tokens[3] == "API" || tokens[3] == "2")
                info.resourceType = ResourceType::API;
            else if (tokens[3] == "Feature" || tokens[3] == "3")
                info.resourceType = ResourceType::Feature;
            else if (tokens[3] == "Report" || tokens[3] == "4")
                info.resourceType = ResourceType::Report;
            else
            {
                // 尝试解析为整数
                try
                {
                    info.resourceType = static_cast<ResourceType>(std::stoi(tokens[3]));
                }
                catch (const std::exception&)
                {
                    DebugOutput("[DAC] 无法解析 ResourceType，使用默认值 File\n");
                    info.resourceType = ResourceType::File;
                }
            }
            
            // 解析 isPublic
            info.isPublic = (tokens[4] == "1" || tokens[4] == "true" || tokens[4] == "True");
            
            // 解析 SecurityLabel（可选字段）
            if (tokens.size() >= 6 && !tokens[5].empty())
            {
                try
                {
                    int labelValue = std::stoi(tokens[5]);
                    info.securityLabel = static_cast<SecurityLabel>(labelValue);
                }
                catch (const std::exception&)
                {
                    info.securityLabel = SecurityLabel::Internal; // 默认值
                }
            }
            else
            {
                info.securityLabel = SecurityLabel::Internal; // 默认值
            }
            
#ifdef _DEBUG
            std::ostringstream debugMsg;
            debugMsg << "[DAC] GetResourceInfo: " << info.resourceName 
                     << ", owner=" << info.owner 
                     << ", type=" << tokens[3]
                     << ", public=" << tokens[4]
                     << ", securityLabel=" << static_cast<int>(info.securityLabel) << "\n";
            DebugOutput(debugMsg.str().c_str());
#endif
        }
        catch (const std::exception& e)
        {
            std::ostringstream errMsg;
            errMsg << "[DAC] GetResourceInfo 解析失败: " << e.what() << "\n";
            DebugOutput(errMsg.str().c_str());
        }
    }

    return info;
}

std::vector<ResourceInfo> DACClient::GetMyOwnedResources()
{
    std::ostringstream oss;
    oss << "DAC_GET_OWNED_RESOURCES|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    std::vector<ResourceInfo> resources;

    if (tokens.size() > 1 && tokens[0] == "SUCCESS")
    {
        int count = std::stoi(tokens[1]);
        size_t index = 2;

        for (int i = 0; i < count && index + 4 <= tokens.size(); i++)
        {
            ResourceInfo info;
            info.resourceId = tokens[index++];
            info.resourceName = tokens[index++];
            info.resourceType = static_cast<ResourceType>(std::stoi(tokens[index++]));
            info.owner = tokens[index++];
            info.isPublic = (tokens[index++] == "1");

            resources.push_back(info);
        }
    }

    return resources;
}

std::vector<ResourceInfo> DACClient::GetMyAccessibleResources(AccessControlType minPermission)
{
    std::ostringstream oss;
    oss << "DAC_GET_ACCESSIBLE_RESOURCES|" << m_currentUser << "|" 
        << static_cast<int>(minPermission);

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    std::vector<ResourceInfo> resources;

    if (tokens.size() > 1 && tokens[0] == "SUCCESS")
    {
        int count = std::stoi(tokens[1]);
        size_t index = 2;

        for (int i = 0; i < count && index + 4 <= tokens.size(); i++)
        {
            ResourceInfo info;
            info.resourceId = tokens[index++];
            info.resourceName = tokens[index++];
            info.resourceType = static_cast<ResourceType>(std::stoi(tokens[index++]));
            info.owner = tokens[index++];
            info.isPublic = (tokens[index++] == "1");

            resources.push_back(info);
        }
    }

    return resources;
}

// ========== 权限管理 ==========

bool DACClient::GrantPermission(const std::string& resourceId,
                               const std::string& targetUser,
                               AccessControlType permission)
{
    std::ostringstream oss;
    oss << "DAC_GRANT_PERMISSION|" << resourceId << "|" 
        << targetUser << "|" << static_cast<int>(permission) << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    if (!tokens.empty() && tokens[0] == "SUCCESS")
    {
        std::ostringstream debugMsg;
        debugMsg << "[DAC] 授权成功: " << targetUser << " -> " 
                 << PermissionToString(permission) << " on " << resourceId << "\n";
        DebugOutput(debugMsg.str().c_str());
        return true;
    }

    return false;
}

bool DACClient::GrantCapability(const std::string& resourceId,
                               const std::string& targetUser,
                               AccessControlType permission,
                               int ttlDays)
{
    std::ostringstream oss;
    oss << "DAC_GRANT_CAPABILITY|" << resourceId << "|" << targetUser << "|"
        << static_cast<int>(permission) << "|" << m_currentUser << "|" << ttlDays;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    if (!tokens.empty() && tokens[0] == "SUCCESS")
    {
        std::ostringstream debugMsg;
        debugMsg << "[DAC] Capability签发成功: " << targetUser << " -> "
                 << PermissionToString(permission) << " on " << resourceId
                 << ", ttlDays=" << ttlDays << "\n";
        DebugOutput(debugMsg.str().c_str());
        return true;
    }

    return false;
}

bool DACClient::RevokeCapability(const std::string& resourceId,
                                 const std::string& targetUser,
                                 AccessControlType permission)
{
    std::ostringstream oss;
    oss << "DAC_REVOKE_CAPABILITY|" << resourceId << "|" 
        << targetUser << "|" << static_cast<int>(permission) << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    if (!tokens.empty() && tokens[0] == "SUCCESS")
    {
        std::ostringstream debugMsg;
        debugMsg << "[DAC] Capability撤销成功: " << targetUser << " <- " 
                 << PermissionToString(permission) << " on " << resourceId << "\n";
        DebugOutput(debugMsg.str().c_str());
        return true;
    }

    return false;
}

bool DACClient::RevokePermission(const std::string& resourceId,
                                const std::string& targetUser,
                                AccessControlType permission)
{
    std::ostringstream oss;
    oss << "DAC_REVOKE_PERMISSION|" << resourceId << "|" 
        << targetUser << "|" << static_cast<int>(permission) << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    if (!tokens.empty() && tokens[0] == "SUCCESS")
    {
        std::ostringstream debugMsg;
        debugMsg << "[DAC] 撤销权限成功: " << targetUser << " <- " 
                 << PermissionToString(permission) << " on " << resourceId << "\n";
        DebugOutput(debugMsg.str().c_str());
        return true;
    }

    return false;
}

bool DACClient::CheckPermission(const std::string& resourceId,
                               AccessControlType permission)
{
    return TryCheckPermissionWithCapabilityFeedback(resourceId, m_currentUser, permission, true);
}

DACClient::CapabilityCheckResult DACClient::ParseCapabilityCheckResponse(const std::vector<std::string>& tokens, std::string& errorMessage) const
{
    errorMessage.clear();

    if (tokens.empty())
        return CapabilityCheckResult::OtherError;

    if (tokens[0] == "SUCCESS")
        return CapabilityCheckResult::Allowed;

    if (tokens[0] == "ERROR")
    {
        if (tokens.size() >= 2)
        {
            errorMessage = tokens[1];
            if (tokens[1] == "capability未启用") return CapabilityCheckResult::NotEnabled;
            if (tokens[1] == "capability不存在") return CapabilityCheckResult::NotFound;
            if (tokens[1] == "capability已过期") return CapabilityCheckResult::Expired;
        }
        return CapabilityCheckResult::OtherError;
    }

    return CapabilityCheckResult::OtherError;
}

void DACClient::ShowCapabilityErrorMessage(CapabilityCheckResult result, const std::string& errorMessage) const
{
    CString message;
    switch (result)
    {
    case CapabilityCheckResult::NotEnabled:
        message = _T("Capability未启用");
        break;
    case CapabilityCheckResult::NotFound:
        message = _T("Capability不存在");
        break;
    case CapabilityCheckResult::Expired:
        message = _T("Capability已过期");
        break;
    default:
        message = CA2T(errorMessage.c_str(), CP_UTF8);
        if (message.IsEmpty())
            message = _T("Capability检查失败");
        break;
    }

    MessageBox(nullptr, message, _T("权限提示"), MB_OK | MB_ICONWARNING);
}

bool DACClient::TryCheckPermissionWithCapabilityFeedback(const std::string& resourceId,
                                                        const std::string& username,
                                                        AccessControlType permission,
                                                        bool showUiFeedback)
{
    std::ostringstream oss;
    oss << "DAC_CHECK_PERMISSION|" << resourceId << "|" 
        << username << "|" << static_cast<int>(permission);

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[DAC] CheckPermission response: tokens.size=" << tokens.size();
    if (tokens.size() >= 1) debugMsg << ", tokens[0]=" << tokens[0];
    if (tokens.size() >= 2) debugMsg << ", tokens[1]=" << tokens[1];
    debugMsg << "\n";
    DebugOutput(debugMsg.str().c_str());
#endif

    std::string errorMessage;
    auto capabilityResult = ParseCapabilityCheckResponse(tokens, errorMessage);
    if (capabilityResult == CapabilityCheckResult::Allowed)
    {
        if (tokens.size() >= 2 && tokens[0] == "SUCCESS")
        {
            bool result = (tokens[1] == "TRUE" || tokens[1] == "True" || tokens[1] == "1");
#ifdef _DEBUG
            std::ostringstream resultMsg;
            resultMsg << "[DAC] CheckPermission result: " << (result ? "TRUE" : "FALSE") << "\n";
            DebugOutput(resultMsg.str().c_str());
#endif
            return result;
        }
    }
    else if (capabilityResult != CapabilityCheckResult::OtherError)
    {
#ifdef _DEBUG
        std::ostringstream capMsg;
        capMsg << "[DAC] Capability检查失败: " << errorMessage << "\n";
        DebugOutput(capMsg.str().c_str());
#endif
        if (showUiFeedback)
            ShowCapabilityErrorMessage(capabilityResult, errorMessage);
        return false;
    }

    return false;
}

bool DACClient::CheckUserPermission(const std::string& resourceId,
                                   const std::string& username,
                                   AccessControlType permission)
{
    std::ostringstream oss;
    oss << "DAC_CHECK_PERMISSION|" << resourceId << "|" 
        << username << "|" << static_cast<int>(permission);

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[DAC] CheckPermission response: tokens.size=" << tokens.size();
    if (tokens.size() >= 1) debugMsg << ", tokens[0]=" << tokens[0];
    if (tokens.size() >= 2) debugMsg << ", tokens[1]=" << tokens[1];
    debugMsg << "\n";
    DebugOutput(debugMsg.str().c_str());
#endif

    std::string errorMessage;
    auto capabilityResult = ParseCapabilityCheckResponse(tokens, errorMessage);
    if (capabilityResult == CapabilityCheckResult::Allowed)
    {
        if (tokens.size() >= 2 && tokens[0] == "SUCCESS")
        {
            bool result = (tokens[1] == "TRUE" || tokens[1] == "True" || tokens[1] == "1");
#ifdef _DEBUG
            std::ostringstream resultMsg;
            resultMsg << "[DAC] CheckPermission result: " << (result ? "TRUE" : "FALSE") << "\n";
            DebugOutput(resultMsg.str().c_str());
#endif
            return result;
        }
    }
    else if (capabilityResult != CapabilityCheckResult::OtherError)
    {
#ifdef _DEBUG
        std::ostringstream capMsg;
        capMsg << "[DAC] Capability检查失败: " << errorMessage << "\n";
        DebugOutput(capMsg.str().c_str());
#endif
        return false;
    }

    return false;
}

bool DACClient::TransferOwnership(const std::string& resourceId,
                                 const std::string& newOwner)
{
    std::ostringstream oss;
    oss << "DAC_TRANSFER_OWNERSHIP|" << resourceId << "|" 
        << newOwner << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    return !tokens.empty() && tokens[0] == "SUCCESS";
}

bool DACClient::SetResourcePublic(const std::string& resourceId, bool isPublic)
{
    std::ostringstream oss;
    oss << "DAC_SET_PUBLIC|" << resourceId << "|" 
        << (isPublic ? "1" : "0") << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    return !tokens.empty() && tokens[0] == "SUCCESS";
}

// ========== MAC强制访问控制 ==========

bool DACClient::SetResourceSecurityLabel(const std::string& resourceId, SecurityLabel label)
{
    std::ostringstream oss;
    oss << "DAC_SET_SECURITY_LABEL|" << resourceId << "|" 
        << static_cast<int>(label) << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[MAC] SetResourceSecurityLabel: resourceId=" << resourceId 
             << ", label=" << static_cast<int>(label) 
             << ", result=" << ((!tokens.empty() && tokens[0] == "SUCCESS") ? "SUCCESS" : "FAILED") << "\n";
    DebugOutput(debugMsg.str().c_str());
#endif

    return !tokens.empty() && tokens[0] == "SUCCESS";
}

bool DACClient::SetUserSecurityLabel(const std::string& username, SecurityLabel label)
{
    std::ostringstream oss;
    oss << "DAC_SET_USER_LABEL|" << username << "|" 
        << static_cast<int>(label) << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[MAC] SetUserSecurityLabel: username=" << username 
             << ", label=" << static_cast<int>(label) 
             << ", result=" << ((!tokens.empty() && tokens[0] == "SUCCESS") ? "SUCCESS" : "FAILED") << "\n";
    DebugOutput(debugMsg.str().c_str());
#endif

    return !tokens.empty() && tokens[0] == "SUCCESS";
}

bool DACClient::SetUserRole(const std::string& username, UserRole role)
{
    std::ostringstream oss;
    oss << "DAC_SET_USER_ROLE|" << username << "|" 
        << static_cast<int>(role) << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[角色管理] SetUserRole: username=" << username 
             << ", role=" << static_cast<int>(role) 
             << ", result=" << ((!tokens.empty() && tokens[0] == "SUCCESS") ? "SUCCESS" : "FAILED") << "\n";
    DebugOutput(debugMsg.str().c_str());
#endif

    return !tokens.empty() && tokens[0] == "SUCCESS";
}

bool DACClient::GetUserInfo(const std::string& username, UserRole& role, SecurityLabel& label, bool& isAdmin)
{
    std::ostringstream oss;
    oss << "DAC_GET_USER_INFO|" << username << "|" << m_currentUser;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    // 服务端返回格式: SUCCESS|userRole|securityLabel|isAdmin
    if (tokens.size() >= 4 && tokens[0] == "SUCCESS")
    {
        try
        {
            role = static_cast<UserRole>(std::stoi(tokens[1]));
            label = static_cast<SecurityLabel>(std::stoi(tokens[2]));
            isAdmin = (role == UserRole::SecurityAdministrator || role == UserRole::SystemAdministrator);

#ifdef _DEBUG
            std::ostringstream debugMsg;
            debugMsg << "[DAC] GetUserInfo: username=" << username
                     << ", role=" << static_cast<int>(role)
                     << ", label=" << static_cast<int>(label)
                     << ", isAdmin=" << isAdmin << "\n";
            DebugOutput(debugMsg.str().c_str());
#endif
            return true;
        }
        catch (const std::exception& e)
        {
            std::ostringstream errMsg;
            errMsg << "[DAC] GetUserInfo 解析失败: " << e.what() << "\n";
            DebugOutput(errMsg.str().c_str());
        }
    }

    // 默认值
    role = UserRole::OrdinaryUser;
    label = SecurityLabel::Internal;
    isAdmin = false;
    return false;
}

std::string DACClient::GetSecurityLabelDescription(SecurityLabel label)
{
    switch (label)
    {
    case SecurityLabel::Public: return "公开";
    case SecurityLabel::Internal: return "内部";
    case SecurityLabel::Secret: return "秘密";
    case SecurityLabel::Confidential: return "机密";
    default: return "未知";
    }
}

std::string DACClient::GetUserRoleDescription(UserRole role)
{
    switch (role)
    {
    case UserRole::OrdinaryUser: return "普通用户";
    case UserRole::SecurityAdministrator: return "安全管理员";
    case UserRole::AuditAdministrator: return "审计管理员";
    case UserRole::SystemAdministrator: return "系统管理员";
    default: return "未知角色";
    }
}

bool DACClient::GetAccessMode(AccessMode& mode)
{
    std::string response = SendDACRequest("GET_ACCESS_MODE");
    auto tokens = ParseResponse(response);
    if (tokens.size() >= 2 && tokens[0] == "SUCCESS")
    {
        if (tokens[1] == "DAC") mode = AccessMode::DAC;
        else if (tokens[1] == "MAC") mode = AccessMode::MAC;
        else if (tokens[1] == "HYBRID") mode = AccessMode::HYBRID;
        else mode = AccessMode::DAC;
        return true;
    }
    return false;
}

// ========== 审计日志 ==========

std::vector<AccessAuditLog> DACClient::GetResourceAccessLogs(const std::string& resourceId, int limit)
{
    std::ostringstream oss;
    oss << "DAC_GET_RESOURCE_LOGS|" << resourceId << "|" << limit;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    std::vector<AccessAuditLog> logs;

    if (tokens.size() > 1 && tokens[0] == "SUCCESS")
    {
        int count = std::stoi(tokens[1]);
        size_t index = 2;

        for (int i = 0; i < count && index + 6 <= tokens.size(); i++)
        {
            AccessAuditLog log;
            log.username = tokens[index++];
            log.resourceId = tokens[index++];
            log.resourceName = tokens[index++];
            log.action = tokens[index++];
            log.accessGranted = (tokens[index++] == "1");
            log.timestamp = tokens[index++];
            log.details = tokens[index++];

            logs.push_back(log);
        }
    }

    return logs;
}

std::vector<AccessAuditLog> DACClient::GetMyAccessLogs(int limit)
{
    std::ostringstream oss;
    oss << "DAC_GET_USER_LOGS|" << m_currentUser << "|" << limit;

    std::string response = SendDACRequest(oss.str());
    auto tokens = ParseResponse(response);

    std::vector<AccessAuditLog> logs;

    if (tokens.size() > 1 && tokens[0] == "SUCCESS")
    {
        int count = std::stoi(tokens[1]);
        size_t index = 2;

        for (int i = 0; i < count && index + 6 <= tokens.size(); i++)
        {
            AccessAuditLog log;
            log.username = tokens[index++];
            log.resourceId = tokens[index++];
            log.resourceName = tokens[index++];
            log.action = tokens[index++];
            log.accessGranted = (tokens[index++] == "1");
            log.timestamp = tokens[index++];
            log.details = tokens[index++];

            logs.push_back(log);
        }
    }

    return logs;
}

// ========== 工具方法 ==========

std::string DACClient::PermissionToString(AccessControlType permission)
{
    switch (permission)
    {
    case AccessControlType::Read: return "Read";
    case AccessControlType::Write: return "Write";
    case AccessControlType::Execute: return "Execute";
    case AccessControlType::Delete: return "Delete";
    case AccessControlType::Admin: return "Admin";
    default: return "Unknown";
    }
}

std::string DACClient::ResourceTypeToString(ResourceType type)
{
    switch (type)
    {
    case ResourceType::File: return "文件";
    case ResourceType::Database: return "数据库";
    case ResourceType::API: return "API";
    case ResourceType::Feature: return "功能";
    case ResourceType::Report: return "报表";
    default: return "未知";
    }
}

AccessControlType DACClient::StringToPermission(const std::string& str)
{
    if (str == "Read") return AccessControlType::Read;
    if (str == "Write") return AccessControlType::Write;
    if (str == "Execute") return AccessControlType::Execute;
    if (str == "Delete") return AccessControlType::Delete;
    if (str == "Admin") return AccessControlType::Admin;
    return AccessControlType::Read;
}

std::string DACClient::GetPermissionDescription(int permissions)
{
    std::string desc;

    if (permissions & static_cast<int>(AccessControlType::Read))
        desc += "读取 ";
    if (permissions & static_cast<int>(AccessControlType::Write))
        desc += "写入 ";
    if (permissions & static_cast<int>(AccessControlType::Execute))
        desc += "执行 ";
    if (permissions & static_cast<int>(AccessControlType::Delete))
        desc += "删除 ";
    if (permissions & static_cast<int>(AccessControlType::Admin))
        desc += "管理 ";

    if (desc.empty())
        desc = "无权限";
    else
        desc.pop_back(); // 移除最后的空格

    return desc;
}
