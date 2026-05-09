#include "pch.h"
#include "FileManagerClient.h"
#include "NetworkManager.h"
#include <sstream>
#include <algorithm>

FileManagerClient::FileManagerClient(NetworkManager& networkManager, DACClient& dacClient)
    : m_networkManager(networkManager)
    , m_dacClient(dacClient)
{
}

FileManagerClient::~FileManagerClient()
{
}

void FileManagerClient::SetCurrentUser(const std::string& username)
{
    m_currentUser = username;
    m_dacClient.SetCurrentUser(username);
}

std::string FileManagerClient::SendFileRequest(const std::string& command)
{
    if (!m_networkManager.IsConnected())
    {
        DebugOutput("[FileManager] 网络未连接\n");
        return "ERROR|NetworkNotConnected\n\n";
    }

    std::string request = command + "\n\n";
    
#ifdef _DEBUG
    std::string debugMsg = "[文件请求] " + command + "\n";
    DebugOutput(debugMsg.c_str());
#endif

    return m_networkManager.SendRequest(request);
}

std::vector<std::string> FileManagerClient::ParseResponse(const std::string& response)
{
    std::vector<std::string> tokens;
    std::stringstream ss(response);
    std::string token;

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[FileManager] ParseResponse: \"" << response << "\"\n";
    DebugOutput(debugMsg.str().c_str());
#endif

    while (std::getline(ss, token, '|'))
    {
        // 移除所有换行符
        token.erase(std::remove(token.begin(), token.end(), '\n'), token.end());
        token.erase(std::remove(token.begin(), token.end(), '\r'), token.end());
        
        // 注意：这里不检查empty，因为空字符串也是有效的字段（比如空文件内容）
        // 但我们需要保留字段位置
        tokens.push_back(token);
#ifdef _DEBUG
        std::ostringstream tokenMsg;
        tokenMsg << "[FileManager] Token[" << tokens.size() - 1 << "]: \"" << token << "\" (len=" << token.length() << ")\n";
        DebugOutput(tokenMsg.str().c_str());
#endif
    }

#ifdef _DEBUG
    std::ostringstream countMsg;
    countMsg << "[FileManager] 总共解析到 " << tokens.size() << " 个 token\n";
    DebugOutput(countMsg.str().c_str());
#endif

    return tokens;
}

// ========== 文件操作 ==========

bool FileManagerClient::CreateFile(const std::string& fileName, const std::string& content, std::string& fileId)
{
    std::ostringstream oss;
    oss << "FILE_CREATE|" << fileName << "|" << m_currentUser << "|" << content;

    std::string response = SendFileRequest(oss.str());
    auto tokens = ParseResponse(response);

    if (tokens.size() >= 2 && tokens[0] == "SUCCESS")
    {
        fileId = tokens[1];
        
        std::ostringstream debugMsg;
        debugMsg << "[FileManager] 文件创建成功: " << fileName << " (ID: " << fileId << ")\n";
        DebugOutput(debugMsg.str().c_str());
        return true;
    }

    return false;
}

std::string FileManagerClient::ReadFile(const std::string& fileId)
{
    std::ostringstream oss;
    oss << "FILE_READ|" << fileId << "|" << m_currentUser;

    std::string response = SendFileRequest(oss.str());
    auto tokens = ParseResponse(response);

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[FileManager] ReadFile response tokens: " << tokens.size() << "\n";
    if (!tokens.empty())
    {
        debugMsg << "[FileManager] ReadFile status: " << tokens[0] << "\n";
    }
    DebugOutput(debugMsg.str().c_str());
#endif

    if (tokens.size() >= 1 && tokens[0] == "SUCCESS")
    {
        // tokens.size() >= 2 意味着有内容字段，即使为空
        if (tokens.size() >= 2)
        {
            std::string content = tokens[1];
#ifdef _DEBUG
            std::ostringstream contentMsg;
            contentMsg << "[FileManager] ReadFile 成功: content.length=" << content.length() << "\n";
            DebugOutput(contentMsg.str().c_str());
#endif
            return content;  // 文件内容（可能为空）
        }
        else
        {
            DebugOutput("[FileManager] ReadFile: SUCCESS 但缺少内容字段\n");
            // 返回空字符串，表示成功但文件为空
            return "";
        }
    }
    else if (!tokens.empty())
    {
        std::ostringstream errMsg;
        errMsg << "[FileManager] ReadFile 失败: " << tokens[0] << "\n";
        DebugOutput(errMsg.str().c_str());
    }

    // 返回特殊值表示错误（但这样仍然无法区分空文件和错误）
    DebugOutput("[FileManager] ReadFile: 返回空字符串（错误）\n");
    return "";
}

bool FileManagerClient::ReadFile(const std::string& fileId, std::string& content)
{
    std::ostringstream oss;
    oss << "FILE_READ|" << fileId << "|" << m_currentUser;

    std::string response = SendFileRequest(oss.str());
    auto tokens = ParseResponse(response);

#ifdef _DEBUG
    std::ostringstream debugMsg;
    debugMsg << "[FileManager] ReadFile (bool) response tokens: " << tokens.size() << "\n";
    if (!tokens.empty())
    {
        debugMsg << "[FileManager] ReadFile (bool) status: " << tokens[0] << "\n";
    }
    DebugOutput(debugMsg.str().c_str());
#endif

    if (tokens.size() >= 1 && tokens[0] == "SUCCESS")
    {
        // 成功读取，即使内容为空
        if (tokens.size() >= 2)
        {
            content = tokens[1];
        }
        else
        {
            content = "";  // 空文件
        }
        
#ifdef _DEBUG
        std::ostringstream contentMsg;
        contentMsg << "[FileManager] ReadFile (bool) 成功: content.length=" << content.length() << "\n";
        DebugOutput(contentMsg.str().c_str());
#endif
        return true;
    }
    else if (!tokens.empty())
    {
        std::ostringstream errMsg;
        errMsg << "[FileManager] ReadFile (bool) 失败: " << tokens[0] << "\n";
        DebugOutput(errMsg.str().c_str());
    }

    content = "";
    return false;
}

bool FileManagerClient::EditFile(const std::string& fileId, const std::string& newContent)
{
    std::ostringstream oss;
    oss << "FILE_EDIT|" << fileId << "|" << m_currentUser << "|" << newContent;

    std::string response = SendFileRequest(oss.str());
    auto tokens = ParseResponse(response);

    if (!tokens.empty() && tokens[0] == "SUCCESS")
    {
        DebugOutput("[FileManager] 文件编辑成功\n");
        return true;
    }

    return false;
}

bool FileManagerClient::DeleteFile(const std::string& fileId)
{
    std::ostringstream oss;
    oss << "FILE_DELETE|" << fileId << "|" << m_currentUser;

    std::string response = SendFileRequest(oss.str());
    auto tokens = ParseResponse(response);

    if (!tokens.empty() && tokens[0] == "SUCCESS")
    {
        DebugOutput("[FileManager] 文件删除成功\n");
        return true;
    }

    return false;
}

std::vector<FileInfoClient> FileManagerClient::GetMyFiles()
{
    std::ostringstream oss;
    oss << "FILE_LIST|" << m_currentUser;

    std::string response = SendFileRequest(oss.str());
    auto tokens = ParseResponse(response);

    std::vector<FileInfoClient> files;

    if (tokens.size() > 1 && tokens[0] == "SUCCESS")
    {
        try
        {
            if (tokens[1].empty())
            {
                DebugOutput("[FileManager] 文件数量字段为空\n");
                return files;
            }
            
            int count = std::stoi(tokens[1]);
            size_t index = 2;

            std::ostringstream debugMsg;
            debugMsg << "[FileManager] 解析文件列表: count=" << count << ", tokens.size=" << tokens.size() << "\n";
            DebugOutput(debugMsg.str().c_str());

            for (int i = 0; i < count && index + 5 <= tokens.size(); i++)
            {
                FileInfoClient info;
                info.fileId = tokens[index++];
                info.fileName = tokens[index++];
                info.owner = tokens[index++];
                
                // 安全解析 fileSize
                try
                {
                    if (!tokens[index].empty())
                    {
                        info.fileSize = std::stoll(tokens[index]);
                        std::ostringstream msg;
                        msg << "[FileManager] 文件 " << info.fileName << " 大小=" << tokens[index] << "\n";
                        DebugOutput(msg.str().c_str());
                    }
                    else
                    {
                        DebugOutput("[FileManager] 文件大小字段为空，使用默认值0\n");
                        info.fileSize = 0;
                    }
                }
                catch (const std::exception& e)
                {
                    std::ostringstream errMsg;
                    errMsg << "[FileManager] 解析文件大小失败: '" << tokens[index] << "', 错误: " << e.what() << "\n";
                    DebugOutput(errMsg.str().c_str());
                    info.fileSize = 0;
                }
                index++;
                
                info.createdTime = tokens[index++];
                
                // 安全解析 permissions
                try
                {
                    if (!tokens[index].empty())
                    {
                        info.permissions = std::stoi(tokens[index]);
                        std::ostringstream msg;
                        msg << "[FileManager] 文件 " << info.fileName << " 权限=" << tokens[index] << "\n";
                        DebugOutput(msg.str().c_str());
                    }
                    else
                    {
                        DebugOutput("[FileManager] 权限字段为空，使用默认值0\n");
                        info.permissions = 0;
                    }
                }
                catch (const std::exception& e)
                {
                    std::ostringstream errMsg;
                    errMsg << "[FileManager] 解析权限失败: '" << tokens[index] << "', 错误: " << e.what() << "\n";
                    DebugOutput(errMsg.str().c_str());
                    info.permissions = 0;
                }
                index++;

                files.push_back(info);
            }
        }
        catch (const std::exception& e)
        {
            std::ostringstream errMsg;
            errMsg << "[FileManager] 解析文件列表异常: " << e.what() << "\n";
            DebugOutput(errMsg.str().c_str());
        }
    }

    return files;
}

FileInfoClient FileManagerClient::GetFileInfo(const std::string& fileId)
{
    std::ostringstream oss;
    oss << "FILE_INFO|" << fileId << "|" << m_currentUser;

    std::string response = SendFileRequest(oss.str());
    auto tokens = ParseResponse(response);

    FileInfoClient info;
    info.fileId = fileId;

    if (tokens.size() >= 6 && tokens[0] == "SUCCESS")
    {
        try
        {
            info.fileName = tokens[1];
            info.owner = tokens[2];
            
            // 安全解析 fileSize
            try
            {
                if (!tokens[3].empty())
                {
                    info.fileSize = std::stoll(tokens[3]);
                }
                else
                {
                    DebugOutput("[FileManager] GetFileInfo: 文件大小字段为空\n");
                    info.fileSize = 0;
                }
            }
            catch (const std::exception& e)
            {
                std::ostringstream errMsg;
                errMsg << "[FileManager] GetFileInfo 解析文件大小失败: '" << tokens[3] << "', 错误: " << e.what() << "\n";
                DebugOutput(errMsg.str().c_str());
                info.fileSize = 0;
            }
            
            info.createdTime = tokens[4];
            
            // 安全解析 permissions
            try
            {
                if (!tokens[5].empty())
                {
                    info.permissions = std::stoi(tokens[5]);
                }
                else
                {
                    DebugOutput("[FileManager] GetFileInfo: 权限字段为空\n");
                    info.permissions = 0;
                }
            }
            catch (const std::exception& e)
            {
                std::ostringstream errMsg;
                errMsg << "[FileManager] GetFileInfo 解析权限失败: '" << tokens[5] << "', 错误: " << e.what() << "\n";
                DebugOutput(errMsg.str().c_str());
                info.permissions = 0;
            }
        }
        catch (const std::exception& e)
        {
            std::ostringstream errMsg;
            errMsg << "[FileManager] GetFileInfo 异常: " << e.what() << "\n";
            DebugOutput(errMsg.str().c_str());
        }
    }

    return info;
}

// ========== 权限管理 ==========

bool FileManagerClient::ShareFile(const std::string& fileId, const std::string& targetUser, bool canEdit)
{
    AccessControlType permission = canEdit ? 
        (AccessControlType::Read | AccessControlType::Write) : 
        AccessControlType::Read;

    return m_dacClient.GrantPermission(fileId, targetUser, permission);
}

bool FileManagerClient::UnshareFile(const std::string& fileId, const std::string& targetUser)
{
    // 撤销所有权限
    AccessControlType allPermissions = AccessControlType::Read | AccessControlType::Write | 
                                      AccessControlType::Execute | AccessControlType::Delete;
    
    return m_dacClient.RevokePermission(fileId, targetUser, allPermissions);
}

bool FileManagerClient::CanRead(const std::string& fileId)
{
    return m_dacClient.CheckPermission(fileId, AccessControlType::Read);
}

bool FileManagerClient::CanEdit(const std::string& fileId)
{
    return m_dacClient.CheckPermission(fileId, AccessControlType::Write);
}

bool FileManagerClient::CanDelete(const std::string& fileId)
{
    return m_dacClient.CheckPermission(fileId, AccessControlType::Delete);
}

bool FileManagerClient::IsOwner(const std::string& fileId)
{
    ResourceInfo info = m_dacClient.GetResourceInfo(fileId);
    return info.owner == m_currentUser;
}

// ========== 工具方法 ==========

std::string FileManagerClient::FormatFileSize(long long bytes)
{
    const char* units[] = { "B", "KB", "MB", "GB", "TB" };
    int unitIndex = 0;
    double size = static_cast<double>(bytes);

    while (size >= 1024.0 && unitIndex < 4)
    {
        size /= 1024.0;
        unitIndex++;
    }

    char buffer[64];
    sprintf_s(buffer, sizeof(buffer), "%.2f %s", size, units[unitIndex]);
    return std::string(buffer);
}

std::string FileManagerClient::GetPermissionDescription(int permissions)
{
    std::string desc;

    if (permissions & static_cast<int>(AccessControlType::Read))
        desc += "读取 ";
    if (permissions & static_cast<int>(AccessControlType::Write))
        desc += "编辑 ";
    if (permissions & static_cast<int>(AccessControlType::Delete))
        desc += "删除 ";
    if (permissions & static_cast<int>(AccessControlType::Admin))
        desc += "管理 ";

    if (desc.empty())
        desc = "无权限";
    else if (desc.length() > 0)
        desc.pop_back(); // 移除最后的空格

    return desc;
}
