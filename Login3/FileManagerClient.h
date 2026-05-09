#pragma once
#include <string>
#include <vector>
#include "DACClient.h"

// 文件信息结构
struct FileInfoClient
{
    std::string fileId;
    std::string fileName;
    std::string owner;
    long long fileSize;
    std::string createdTime;
    std::string modifiedTime;
    int permissions;  // 当前用户对此文件的权限
};

// 前置声明
class NetworkManager;

/// <summary>
/// 文件管理客户端
/// 基于DAC权限控制的文件操作接口
/// </summary>
class FileManagerClient
{
private:
    NetworkManager& m_networkManager;
    DACClient& m_dacClient;
    std::string m_currentUser;

    // 发送文件操作请求
    std::string SendFileRequest(const std::string& command);
    
    // 解析响应
    std::vector<std::string> ParseResponse(const std::string& response);

public:
    FileManagerClient(NetworkManager& networkManager, DACClient& dacClient);
    ~FileManagerClient();

    // 设置当前用户
    void SetCurrentUser(const std::string& username);

    // ========== 文件操作 ==========
    
    /// <summary>
    /// 创建文件
    /// </summary>
    /// <param name="fileName">文件名</param>
    /// <param name="content">文件内容</param>
    /// <param name="fileId">输出参数：文件ID</param>
    /// <returns>是否成功</returns>
    bool CreateFile(const std::string& fileName, const std::string& content, std::string& fileId);

    /// <summary>
    /// 读取文件内容
    /// </summary>
    /// <param name="fileId">文件ID</param>
    /// <returns>文件内容，失败返回空字符串</returns>
    std::string ReadFile(const std::string& fileId);
    
    /// <summary>
    /// 读取文件内容（带成功标志）
    /// </summary>
    /// <param name="fileId">文件ID</param>
    /// <param name="content">输出参数：文件内容</param>
    /// <returns>是否成功</returns>
    bool ReadFile(const std::string& fileId, std::string& content);

    /// <summary>
    /// 编辑文件（覆盖内容）
    /// </summary>
    /// <param name="fileId">文件ID</param>
    /// <param name="newContent">新内容</param>
    /// <returns>是否成功</returns>
    bool EditFile(const std::string& fileId, const std::string& newContent);

    /// <summary>
    /// 删除文件
    /// </summary>
    /// <param name="fileId">文件ID</param>
    /// <returns>是否成功</returns>
    bool DeleteFile(const std::string& fileId);

    /// <summary>
    /// 获取用户可访问的文件列表
    /// </summary>
    /// <returns>文件信息列表</returns>
    std::vector<FileInfoClient> GetMyFiles();

    /// <summary>
    /// 获取文件信息
    /// </summary>
    FileInfoClient GetFileInfo(const std::string& fileId);

    // ========== 权限管理 ==========
    
    /// <summary>
    /// 分享文件给其他用户
    /// </summary>
    /// <param name="fileId">文件ID</param>
    /// <param name="targetUser">目标用户</param>
    /// <param name="canEdit">是否可编辑（Read+Write），否则只读（Read）</param>
    /// <returns>是否成功</returns>
    bool ShareFile(const std::string& fileId, const std::string& targetUser, bool canEdit = false);

    /// <summary>
    /// 取消分享
    /// </summary>
    bool UnshareFile(const std::string& fileId, const std::string& targetUser);

    /// <summary>
    /// 检查是否可以读取文件
    /// </summary>
    bool CanRead(const std::string& fileId);

    /// <summary>
    /// 检查是否可以编辑文件
    /// </summary>
    bool CanEdit(const std::string& fileId);

    /// <summary>
    /// 检查是否可以删除文件
    /// </summary>
    bool CanDelete(const std::string& fileId);

    /// <summary>
    /// 检查是否是文件所有者
    /// </summary>
    bool IsOwner(const std::string& fileId);

    // ========== 工具方法 ==========
    
    /// <summary>
    /// 格式化文件大小
    /// </summary>
    static std::string FormatFileSize(long long bytes);

    /// <summary>
    /// 获取权限描述
    /// </summary>
    static std::string GetPermissionDescription(int permissions);
};
