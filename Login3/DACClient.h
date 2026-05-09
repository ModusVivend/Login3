#pragma once
#include <string>
#include <vector>
#include <map>

// 用户角色枚举
enum class UserRole
{
    OrdinaryUser = 0,        // 普通用户
    SecurityAdministrator = 1, // 安全管理员
    AuditAdministrator = 2,    // 审计管理员
    SystemAdministrator = 3    // 系统管理员
};

enum class AccessMode
{
    DAC,
    MAC,
    HYBRID
};

// 安全标签（密级）枚举 - MAC强制访问控制
enum class SecurityLabel
{
    Public = 0,      // 公开
    Internal = 1,    // 内部
    Secret = 2,      // 秘密
    Confidential = 3 // 机密
};

// 访问控制类型枚举（与服务端一致）
enum class AccessControlType
{
    Read = 1,       // 读取权限
    Write = 2,      // 写入权限
    Execute = 4,    // 执行权限
    Delete = 8,     // 删除权限
    Admin = 16      // 管理权限
};

// 位运算操作符重载
inline AccessControlType operator|(AccessControlType a, AccessControlType b)
{
    return static_cast<AccessControlType>(static_cast<int>(a) | static_cast<int>(b));
}

inline AccessControlType operator&(AccessControlType a, AccessControlType b)
{
    return static_cast<AccessControlType>(static_cast<int>(a) & static_cast<int>(b));
}

// 资源类型枚举
enum class ResourceType
{
    File = 0,       // 文件资源
    Database = 1,   // 数据库资源
    API = 2,        // API接口资源
    Feature = 3,    // 功能模块资源
    Report = 4      // 报表资源
};

// 资源信息结构
struct ResourceInfo
{
    std::string resourceId;
    std::string resourceName;
    ResourceType resourceType;
    std::string owner;
    bool isPublic;
    SecurityLabel securityLabel = SecurityLabel::Internal;  // MAC密级
    std::map<std::string, int> userPermissions;  // 用户名 -> 权限值
};

// 访问审计日志结构
struct AccessAuditLog
{
    std::string username;
    std::string resourceId;
    std::string resourceName;
    std::string action;
    bool accessGranted;
    std::string timestamp;
    std::string ipAddress;
    std::string details;
};

// 前置声明
class NetworkManager;

/// <summary>
/// 自主访问控制（DAC）客户端类
/// 通过网络协议与服务端MongoDB DAC系统交互
/// </summary>
class DACClient
{
public:
    enum class CapabilityCheckResult
    {
        Allowed,
        NotEnabled,
        NotFound,
        Expired,
        OtherError
    };

private:
    NetworkManager& m_networkManager;
    std::string m_currentUser;
    bool m_isConnected;

    // 发送DAC请求到服务器
    std::string SendDACRequest(const std::string& command);
    
    // 解析服务器响应
    std::vector<std::string> ParseResponse(const std::string& response);

    // 统一处理Capability检查错误
    CapabilityCheckResult ParseCapabilityCheckResponse(const std::vector<std::string>& tokens, std::string& errorMessage) const;
    void ShowCapabilityErrorMessage(CapabilityCheckResult result, const std::string& errorMessage) const;
    bool TryCheckPermissionWithCapabilityFeedback(const std::string& resourceId,
                                                 const std::string& username,
                                                 AccessControlType permission,
                                                 bool showUiFeedback);

public:
    DACClient(NetworkManager& networkManager);
    ~DACClient();

    // 设置当前用户
    void SetCurrentUser(const std::string& username);
    std::string GetCurrentUser() const { return m_currentUser; }

    // 获取网络管理器指针（用于权限管理界面）
    NetworkManager* GetNetworkManager() { return &m_networkManager; }

    // ========== 资源管理 ==========
    
    /// <summary>
    /// 创建资源并设置ACL
    /// </summary>
    bool CreateResource(const std::string& resourceId, 
                       const std::string& resourceName, 
                       ResourceType resourceType);

    /// <summary>
    /// 删除资源（需要Delete权限）
    /// </summary>
    bool DeleteResource(const std::string& resourceId);

    /// <summary>
    /// 获取资源信息
    /// </summary>
    ResourceInfo GetResourceInfo(const std::string& resourceId);

    /// <summary>
    /// 获取当前用户拥有的所有资源
    /// </summary>
    std::vector<ResourceInfo> GetMyOwnedResources();

    /// <summary>
    /// 获取当前用户可访问的所有资源
    /// </summary>
    std::vector<ResourceInfo> GetMyAccessibleResources(AccessControlType minPermission);

    // ========== 权限管理（DAC核心） ==========
    
    /// <summary>
    /// 授予用户权限
    /// </summary>
    bool GrantPermission(const std::string& resourceId, 
                        const std::string& targetUser, 
                        AccessControlType permission);

    /// <summary>
    /// 签发Capability（带过期时间）
    /// </summary>
    bool GrantCapability(const std::string& resourceId,
                         const std::string& targetUser,
                         AccessControlType permission,
                         int ttlDays = 7);

    /// <summary>
    /// 撤销Capability
    /// </summary>
    bool RevokeCapability(const std::string& resourceId,
                          const std::string& targetUser,
                          AccessControlType permission);

    /// <summary>
    /// 撤销用户权限
    /// </summary>
    bool RevokePermission(const std::string& resourceId, 
                         const std::string& targetUser, 
                         AccessControlType permission);

    /// <summary>
    /// 检查权限
    /// </summary>
    bool CheckPermission(const std::string& resourceId, 
                        AccessControlType permission);

    /// <summary>
    /// 检查指定用户的权限（需要有读取ACL的权限）
    /// </summary>
    bool CheckUserPermission(const std::string& resourceId, 
                            const std::string& username,
                            AccessControlType permission);

    /// <summary>
    /// 转移资源所有权（仅所有者可用）
    /// </summary>
    bool TransferOwnership(const std::string& resourceId, 
                          const std::string& newOwner);

    /// <summary>
    /// 设置资源公开状态
    /// </summary>
    bool SetResourcePublic(const std::string& resourceId, bool isPublic);

    // ========== MAC强制访问控制 ==========
    
    /// <summary>
    /// 设置资源安全标签（仅所有者或安全管理员可用）
    /// </summary>
    bool SetResourceSecurityLabel(const std::string& resourceId, SecurityLabel label);

    /// <summary>
    /// 设置用户安全标签（仅安全管理员可用）
    /// </summary>
    bool SetUserSecurityLabel(const std::string& username, SecurityLabel label);

    /// <summary>
    /// 设置用户角色（仅系统管理员可用）
    /// </summary>
    bool SetUserRole(const std::string& username, UserRole role);

    /// <summary>
    /// 获取用户信息（角色和密级）
    /// </summary>
    bool GetUserInfo(const std::string& username, UserRole& role, SecurityLabel& label, bool& isAdmin);

    /// <summary>
    /// 获取安全标签的中文描述
    /// </summary>
    static std::string GetSecurityLabelDescription(SecurityLabel label);

    /// <summary>
    /// 获取当前访问控制模式
    /// </summary>
    bool GetAccessMode(AccessMode& mode);

    /// <summary>
    /// 获取用户角色的中文描述
    /// </summary>
    static std::string GetUserRoleDescription(UserRole role);

    // ========== 审计日志 ==========
    
    /// <summary>
    /// 获取资源的访问日志
    /// </summary>
    std::vector<AccessAuditLog> GetResourceAccessLogs(const std::string& resourceId, int limit = 50);

    /// <summary>
    /// 获取当前用户的访问日志
    /// </summary>
    std::vector<AccessAuditLog> GetMyAccessLogs(int limit = 50);

    // ========== 工具方法 ==========
    
    /// <summary>
    /// 权限转字符串
    /// </summary>
    static std::string PermissionToString(AccessControlType permission);

    /// <summary>
    /// 资源类型转字符串
    /// </summary>
    static std::string ResourceTypeToString(ResourceType type);

    /// <summary>
    /// 字符串转权限
    /// </summary>
    static AccessControlType StringToPermission(const std::string& str);

    /// <summary>
    /// 获取权限的可读描述
    /// </summary>
    static std::string GetPermissionDescription(int permissions);
};
