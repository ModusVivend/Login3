using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;

namespace Login3ServerWinForm
{
    /// <summary>
    /// 文件元数据（自定义类，避免与 System.IO.FileInfo 冲突）
    /// </summary>
    public class FileMetadata
    {
        public string FileId { get; set; } = string.Empty;
        public string FileName { get; set; } = string.Empty;
        public string Owner { get; set; } = string.Empty;
        public long FileSize { get; set; }
        public DateTime CreatedTime { get; set; }
        public DateTime ModifiedTime { get; set; }
        public string FilePath { get; set; } = string.Empty;
    }

    /// <summary>
    /// 带权限控制的文件管理器（简化版）
    /// 仅使用 UserFilePermissions 进行权限管理
    /// </summary>
    public class FileManager
    {
        private readonly UserFilePermissionsManager _filePermissionsManager;
        private readonly DatabaseManager _databaseManager;  // 新增：用于查询用户类型
        private readonly string _fileStoragePath;
        
        // 文件ID到文件名的映射（用于查找）
        private readonly Dictionary<string, string> _fileIdToNameMap = new Dictionary<string, string>();
        // 文件ID到所有者的映射（用于MAC密级回退）
        private readonly Dictionary<string, string> _fileIdToOwnerMap = new Dictionary<string, string>();

        public FileManager(MongoDbManager dacManager, string storagePath = "FileStorage")
        {
            _fileStoragePath = Path.GetFullPath(storagePath);

            // 初始化文件权限管理器
            _filePermissionsManager = new UserFilePermissionsManager();
            if (!_filePermissionsManager.IsConnected)
            {
                throw new Exception("文件权限管理器初始化失败！请检查 MongoDB 连接。");
            }
            System.Diagnostics.Debug.WriteLine("[FileManager] UserFilePermissionsManager 初始化成功");

            // 初始化 DatabaseManager（用于查询用户类型）
            _databaseManager = new DatabaseManager();
            if (!_databaseManager.ConnectToDatabase())
            {
                System.Diagnostics.Debug.WriteLine("[FileManager] 警告: DatabaseManager 连接失败，系统管理员权限检查可能无法正常工作");
            }

            // 确保文件存储目录存在
            if (!Directory.Exists(_fileStoragePath))
            {
                Directory.CreateDirectory(_fileStoragePath);
                System.Diagnostics.Debug.WriteLine($"[FileManager] 创建文件存储目录: {_fileStoragePath}");
            }

            // 加载现有文件映射
            LoadFileMapping();
        }

        /// <summary>
        /// 加载文件ID到文件名的映射
        /// </summary>
        private void LoadFileMapping()
        {
            try
            {
                string mappingFile = Path.Combine(_fileStoragePath, "file_mapping.txt");
                if (File.Exists(mappingFile))
                {
                    var lines = File.ReadAllLines(mappingFile);
                    foreach (var line in lines)
                    {
                        var parts = line.Split('|');
                        if (parts.Length == 3)
                        {
                            _fileIdToNameMap[parts[0]] = parts[1]; // fileId -> fileName
                            _fileIdToOwnerMap[parts[0]] = parts[2]; // fileId -> owner
                        }
                    }
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 加载文件映射: {_fileIdToNameMap.Count} 个文件");
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 加载文件映射失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 保存文件映射
        /// </summary>
        private void SaveFileMapping(string fileId, string fileName, string owner)
        {
            try
            {
                string mappingFile = Path.Combine(_fileStoragePath, "file_mapping.txt");
                File.AppendAllText(mappingFile, $"{fileId}|{fileName}|{owner}\n");
                _fileIdToNameMap[fileId] = fileName;
                _fileIdToOwnerMap[fileId] = owner;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 保存文件映射失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 创建文件
        /// </summary>
        public bool CreateFile(string fileName, string content, string owner, out string fileId)
        {
            fileId = string.Empty;

            try
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 开始创建文件: {fileName}, 所有者: {owner}");
                
                // 生成唯一文件ID
                fileId = Guid.NewGuid().ToString("N");
                string filePath = Path.Combine(_fileStoragePath, fileId + ".dat");

                // 写入文件内容
                File.WriteAllText(filePath, content);
                System.Diagnostics.Debug.WriteLine($"[FileManager] 文件写入成功: {filePath}");

                // 保存文件映射
                SaveFileMapping(fileId, fileName, owner);

                // 添加到 UserFilePermissions 集合
                bool permAdded = _filePermissionsManager.SetFilePermission(owner, fileName, "ORWX");
                if (permAdded)
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 文件权限已添加: {owner} -> {fileName} = ORWX");
                }
                else
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 警告: 添加文件权限失败");
                }

                System.Diagnostics.Debug.WriteLine($"[FileManager] 文件创建成功: {fileName} (ID: {fileId})");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 创建文件失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 读取文件内容（带权限检查）
        /// </summary>
        public string ReadFile(string fileId, string username)
        {
            try
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 尝试读取文件: fileId={fileId}, user={username}");
                
                string filePath = Path.Combine(_fileStoragePath, fileId + ".dat");
                if (!File.Exists(filePath))
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 文件不存在: {filePath}");
                    return null;
                }

                // 获取文件名
                if (!_fileIdToNameMap.TryGetValue(fileId, out string fileName))
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 文件映射不存在: {fileId}");
                    return null;
                }

                // 检查权限（R 或 O）
                bool hasPermission = _filePermissionsManager.CheckPermission(username, fileName, 'R') ||
                                    _filePermissionsManager.CheckPermission(username, fileName, 'O');
                
                if (!hasPermission)
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 用户 {username} 没有文件 {fileName} 的读取权限");
                    return null;
                }

                string content = File.ReadAllText(filePath);
                System.Diagnostics.Debug.WriteLine($"[FileManager] 文件读取成功: {content.Length} 字节");
                return content;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 读取文件失败: {ex.Message}");
                return null;
            }
        }

        /// <summary>
        /// 编辑文件（覆盖内容，带权限检查）
        /// </summary>
        public bool EditFile(string fileId, string newContent, string username)
        {
            try
            {
                string filePath = Path.Combine(_fileStoragePath, fileId + ".dat");
                if (!File.Exists(filePath))
                {
                    return false;
                }

                // 获取文件名
                if (!_fileIdToNameMap.TryGetValue(fileId, out string fileName))
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 文件映射不存在: {fileId}");
                    return false;
                }

                // 检查权限（W 或 O）
                bool hasPermission = _filePermissionsManager.CheckPermission(username, fileName, 'W') ||
                                    _filePermissionsManager.CheckPermission(username, fileName, 'O');
                
                if (!hasPermission)
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 用户 {username} 没有文件 {fileName} 的写入权限");
                    return false;
                }

                // 备份原文件
                string backupPath = filePath + ".bak";
                File.Copy(filePath, backupPath, true);

                try
                {
                    // 写入新内容
                    File.WriteAllText(filePath, newContent);
                    File.Delete(backupPath);
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 文件编辑成功: {fileName}");
                    return true;
                }
                catch
                {
                    // 恢复备份
                    File.Copy(backupPath, filePath, true);
                    File.Delete(backupPath);
                    throw;
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 编辑文件失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 删除文件
        /// 权限规则：
        /// 1. 文件所有者（O权限）可以删除自己的文件
        /// 2. 安全管理员（SECURITY_ADMIN）可以删除任何文件（完整的用户管理和文件管理权限）
        /// 3. 系统管理员（SYSTEM_ADMIN）可以删除：
        ///    - 自己创建的文件（拥有O权限）
        ///    - 非属主文件（没有任何用户拥有O权限的文件）
        ///    - 但不能删除属主文件（其他用户拥有O权限的文件）
        /// </summary>
        public bool DeleteFile(string fileId, string username)
        {
            try
            {
                // 获取文件名
                if (!_fileIdToNameMap.TryGetValue(fileId, out string fileName))
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 文件映射不存在: {fileId}");
                    return false;
                }
        
                // 检查用户是否是文件所有者（O权限）
                bool isFileOwner = _filePermissionsManager.CheckPermission(username, fileName, 'O');
                        
                // 检查用户角色
                bool isSystemAdmin = false;
                bool isSecurityAdmin = false;
                var userInfo = _databaseManager?.GetUserChallenge(username);
                if (userInfo != null)
                {
                    isSystemAdmin = (userInfo.UserType == UserType.SYSTEM_ADMIN);
                    isSecurityAdmin = (userInfo.UserType == UserType.SECURITY_ADMIN);
                }
        
                // 权限判断逻辑
                bool canDelete = false;
                string deleteReason = "";
        
                if (isFileOwner)
                {
                    // 规列1：文件所有者可以删除自己的文件
                    canDelete = true;
                    deleteReason = "文件所有者权限";
                }
                else if (isSecurityAdmin)
                {
                    // 规列2：安全管理员可以删除任何文件（完整的管理权限）
                    canDelete = true;
                    deleteReason = "安全管理员权限（完整管理功能）";
                }
                else if (isSystemAdmin)
                {
                    // 规列3：系统管理员的特殊规则
                    // 需要检查文件是否有其他属主
                    bool hasOtherOwner = _filePermissionsManager.HasFileOwner(fileName, username);
                            
                    if (!hasOtherOwner)
                    {
                        // 文件没有属主（非属主文件），系统管理员可以删除
                        canDelete = true;
                        deleteReason = "系统管理员权限（非属主文件）";
                    }
                    else
                    {
                        // 文件有其他属主，系统管理员不能删除
                        canDelete = false;
                        deleteReason = "拒绝：系统管理员不能删除其他用户的属主文件";
                    }
                }
                else
                {
                    // 普通用户且不是所有者
                    canDelete = false;
                    deleteReason = "拒绝：缺少删除权限";
                }

                if (!canDelete)
                {
                    System.Diagnostics.Debug.WriteLine(
                        $"[FileManager] 用户 {username} 不能删除文件 {fileName}: {deleteReason}");
                    return false;
                }

                System.Diagnostics.Debug.WriteLine(
                    $"[FileManager] 允许删除: 用户={username}, 文件={fileName}, 原因={deleteReason}");

                string filePath = Path.Combine(_fileStoragePath, fileId + ".dat");
                
                // 删除物理文件
                if (File.Exists(filePath))
                {
                    File.Delete(filePath);
                }

                // 从映射中移除
                _fileIdToNameMap.Remove(fileId);

                // 从 UserFilePermissions 中删除
                _filePermissionsManager.RemoveFileFromAllUsers(fileName);

                System.Diagnostics.Debug.WriteLine($"[FileManager] 文件删除成功: {fileName} (ID: {fileId})");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 删除文件失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取用户可访问的文件列表
        /// </summary>
        public List<FileMetadata> GetUserFiles(string username, AccessControlType minPermission = AccessControlType.Read)
        {
            var files = new List<FileMetadata>();

            try
            {
                // 获取用户的权限信息
                var userPerms = _filePermissionsManager.GetUserPermissions(username);
                if (userPerms == null)
                    return files;

                // 遍历用户有权限的文件
                foreach (var perm in userPerms.Permissions)
                {
                    string fileName = perm.Key;
                    string permission = perm.Value;

                    // 跳过无权限的文件
                    if (string.IsNullOrEmpty(permission))
                        continue;

                    // 查找文件ID
                    var fileId = _fileIdToNameMap.FirstOrDefault(x => x.Value == fileName).Key;
                    if (string.IsNullOrEmpty(fileId))
                        continue;

                    string filePath = Path.Combine(_fileStoragePath, fileId + ".dat");
                    if (!File.Exists(filePath))
                        continue;

                    var fileInfo = new System.IO.FileInfo(filePath);

                    string realOwner = "未知";
                    _fileIdToOwnerMap.TryGetValue(fileId, out realOwner);

                    files.Add(new FileMetadata
                    {
                        FileId = fileId,
                        FileName = fileName,
                        Owner = realOwner,
                        FileSize = fileInfo.Length,
                        CreatedTime = fileInfo.CreationTime,
                        ModifiedTime = fileInfo.LastWriteTime,
                        FilePath = filePath
                    });
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 获取文件列表失败: {ex.Message}");
            }

            return files;
        }

        /// <summary>
        /// 解析fileId或fileName → fileName
        /// </summary>
        private string ResolveFileName(string fileIdOrName)
        {
            if (_fileIdToNameMap.TryGetValue(fileIdOrName, out string name))
                return name;
            // 如果不是fileId，检查是否直接就是fileName
            if (_fileIdToNameMap.ContainsValue(fileIdOrName))
                return fileIdOrName;
            return null;
        }

        /// <summary>
        /// 授权文件给其他用户
        /// </summary>
        public bool ShareFile(string fileId, string targetUser, AccessControlType permission, string owner)
        {
            try
            {
                string fileName = ResolveFileName(fileId);
                if (fileName == null)
                    return false;

                // 检查当前用户是否是所有者
                bool isOwner = _filePermissionsManager.CheckPermission(owner, fileName, 'O');
                if (!isOwner)
                {
                    System.Diagnostics.Debug.WriteLine($"[FileManager] 用户 {owner} 不是文件 {fileName} 的所有者");
                    return false;
                }

                // 转换权限（简化版：Read=R, Write=W, Read|Write=RW）
                string permStr = "";
                if ((permission & AccessControlType.Read) == AccessControlType.Read)
                    permStr += "R";
                if ((permission & AccessControlType.Write) == AccessControlType.Write)
                    permStr += "W";

                // 设置权限
                return _filePermissionsManager.SetFilePermission(targetUser, fileName, permStr);
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 授权文件失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 撤销文件权限
        /// </summary>
        public bool UnshareFile(string fileId, string targetUser, AccessControlType permission, string owner)
        {
            try
            {
                string fileName = ResolveFileName(fileId);
                if (fileName == null)
                    return false;

                // 检查当前用户是否是所有者
                bool isOwner = _filePermissionsManager.CheckPermission(owner, fileName, 'O');
                if (!isOwner)
                {
                    return false;
                }

                // 移除权限（设置为空字符串）
                return _filePermissionsManager.SetFilePermission(targetUser, fileName, "");
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] 撤销权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取文件信息
        /// </summary>
        public FileMetadata GetFileInfo(string fileId)
        {
            try
            {
                if (!_fileIdToNameMap.TryGetValue(fileId, out string fileName))
                    return null;

                string filePath = Path.Combine(_fileStoragePath, fileId + ".dat");
                if (!File.Exists(filePath))
                    return null;

                var fileInfo = new System.IO.FileInfo(filePath);

                return new FileMetadata
                {
                    FileId = fileId,
                    FileName = fileName,
                    Owner = _fileIdToOwnerMap.TryGetValue(fileId, out string o) ? o : "未知",
                    FileSize = fileInfo.Length,
                    CreatedTime = fileInfo.CreationTime,
                    ModifiedTime = fileInfo.LastWriteTime,
                    FilePath = filePath
                };
            }
            catch
            {
                return null;
            }
        }

        /// <summary>
        /// 获取文件所有者（用于MAC密级回退）
        /// </summary>
        public string GetFileOwner(string fileId)
        {
            _fileIdToOwnerMap.TryGetValue(fileId, out string owner);
            return owner;
        }

        /// <summary>
        /// 检查用户对文件的权限（返回权限字符串）
        /// </summary>
        public int GetUserPermissions(string fileId, string username)
        {
            try
            {
                if (!_fileIdToNameMap.TryGetValue(fileId, out string fileName))
                {
                    return 0;
                }

                var userPerms = _filePermissionsManager.GetUserPermissions(username);
                if (userPerms == null || !userPerms.Permissions.ContainsKey(fileName))
                {
                    return 0;
                }

                string permStr = userPerms.Permissions[fileName];
                
                // 转换为数字权限
                int perm = 0;
                if (permStr.Contains('R')) perm |= (int)AccessControlType.Read;
                if (permStr.Contains('W')) perm |= (int)AccessControlType.Write;
                if (permStr.Contains('X')) perm |= (int)AccessControlType.Execute;
                if (permStr.Contains('O')) perm |= (int)AccessControlType.Delete | (int)AccessControlType.Admin;

                return perm;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"[FileManager] GetUserPermissions 异常: {ex.Message}");
                return 0;
            }
        }
    }
}


