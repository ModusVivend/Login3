using MongoDB.Bson;
using MongoDB.Bson.Serialization.Attributes;
using MongoDB.Driver;
using System;
using System.Collections.Generic;
using System.Linq;

namespace Login3ServerWinForm
{
    /// <summary>
    /// 用户文件权限模型 - 对应 UserFilePermissions 集合
    /// </summary>
    [BsonIgnoreExtraElements]
    public class UserFilePermissions
    {
        [BsonId]
        [BsonRepresentation(BsonType.ObjectId)]
        public string Id { get; set; } = ObjectId.GenerateNewId().ToString();

        /// <summary>
        /// 用户名
        /// </summary>
        [BsonElement("username")]
        public string Username { get; set; } = string.Empty;

        /// <summary>
        /// 文件权限字典 - 文件名 -> 权限字符串
        /// 权限字符串：R(读), W(写), O(所有者), X(执行)
        /// 例如：FILE1 = "R", FILE2 = "RW", PRG1 = "OX"
        /// </summary>
        [BsonElement("permissions")]
        public Dictionary<string, string> Permissions { get; set; } = new Dictionary<string, string>();

        /// <summary>
        /// 创建时间
        /// </summary>
        [BsonElement("created_at")]
        public DateTime CreatedAt { get; set; } = DateTime.Now;

        /// <summary>
        /// 最后更新时间
        /// </summary>
        [BsonElement("updated_at")]
        public DateTime UpdatedAt { get; set; } = DateTime.Now;
    }

    /// <summary>
    /// 用户文件权限管理类
    /// </summary>
    public class UserFilePermissionsManager
    {
        private readonly IMongoClient _client;
        private readonly IMongoDatabase _database;
        private readonly IMongoCollection<UserFilePermissions> _permissionsCollection;
        private bool _isConnected = false;

        /// <summary>
        /// 构造函数
        /// </summary>
        public UserFilePermissionsManager(string connectionString = "mongodb://localhost:27017", string databaseName = "LoginDB_DAC")
        {
            try
            {
                _client = new MongoClient(connectionString);
                _database = _client.GetDatabase(databaseName);
                _permissionsCollection = _database.GetCollection<UserFilePermissions>("UserFilePermissions");

                // 创建索引
                var indexKeys = Builders<UserFilePermissions>.IndexKeys.Ascending(x => x.Username);
                _permissionsCollection.Indexes.CreateOne(new CreateIndexModel<UserFilePermissions>(indexKeys,
                    new CreateIndexOptions { Unique = true }));

                System.Diagnostics.Debug.WriteLine($"UserFilePermissionsManager 连接成功: {connectionString}, 数据库: {databaseName}");
                _isConnected = true;

                // 不再初始化示例数据，由实际文件创建时自动添加
                // InitializeSampleData(); // 已移除
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"UserFilePermissionsManager 连接失败: {ex.Message}");
                _isConnected = false;
            }
        }

        /// <summary>
        /// 检查连接状态
        /// </summary>
        public bool IsConnected => _isConnected;

        /// <summary>
        /// 初始化示例数据（根据您提供的图片）
        /// </summary>
        private void InitializeSampleData()
        {
            try
            {
                // 检查是否已有数据
                var count = _permissionsCollection.CountDocuments(FilterDefinition<UserFilePermissions>.Empty);
                if (count > 0)
                {
                    System.Diagnostics.Debug.WriteLine("UserFilePermissions 集合已有数据，跳过初始化");
                    return;
                }

                System.Diagnostics.Debug.WriteLine("开始初始化 UserFilePermissions 示例数据...");

                // USER-A
                var userA = new UserFilePermissions
                {
                    Username = "USER-A",
                    Permissions = new Dictionary<string, string>
                    {
                        { "FILE1", "R" },    // 读权限
                        { "FILE2", "WO" },   // 写权限 + 所有者
                        { "PRG1", "OX" },    // 所有者 + 执行
                        { "HELP", "R" }      // 读权限
                    }
                };

                // USER-B
                var userB = new UserFilePermissions
                {
                    Username = "USER-B",
                    Permissions = new Dictionary<string, string>
                    {
                        { "FILE1", "R" },
                        { "FILE2", "" },
                        { "PRG1", "" },
                        { "HELP", "R" }
                    }
                };

                // USER-C
                var userC = new UserFilePermissions
                {
                    Username = "USER-C",
                    Permissions = new Dictionary<string, string>
                    {
                        { "FILE1", "RW" },   // 读写权限
                        { "FILE2", "ORW" },  // 所有者 + 读写
                        { "PRG1", "" },
                        { "HELP", "RW" }
                    }
                };

                // USER-D
                var userD = new UserFilePermissions
                {
                    Username = "USER-D",
                    Permissions = new Dictionary<string, string>
                    {
                        { "FILE1", "" },
                        { "FILE2", "" },
                        { "PRG1", "" },
                        { "HELP", "O" }      // 所有者权限
                    }
                };

                // 插入数据
                _permissionsCollection.InsertMany(new[] { userA, userB, userC, userD });
                System.Diagnostics.Debug.WriteLine("UserFilePermissions 示例数据初始化成功！");
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"初始化示例数据失败: {ex.Message}");
            }
        }

        /// <summary>
        /// 获取用户的文件权限
        /// </summary>
        public UserFilePermissions GetUserPermissions(string username)
        {
            try
            {
                var filter = Builders<UserFilePermissions>.Filter.Eq(x => x.Username, username);
                return _permissionsCollection.Find(filter).FirstOrDefault();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取用户权限失败: {ex.Message}");
                return null;
            }
        }

        /// <summary>
        /// 创建或更新用户的文件权限
        /// </summary>
        public bool SetUserPermissions(string username, Dictionary<string, string> permissions)
        {
            try
            {
                var filter = Builders<UserFilePermissions>.Filter.Eq(x => x.Username, username);
                var existingPermissions = _permissionsCollection.Find(filter).FirstOrDefault();

                if (existingPermissions != null)
                {
                    // 更新现有权限
                    existingPermissions.Permissions = permissions;
                    existingPermissions.UpdatedAt = DateTime.Now;
                    _permissionsCollection.ReplaceOne(filter, existingPermissions);
                }
                else
                {
                    // 创建新权限记录
                    var newPermissions = new UserFilePermissions
                    {
                        Username = username,
                        Permissions = permissions
                    };
                    _permissionsCollection.InsertOne(newPermissions);
                }

                System.Diagnostics.Debug.WriteLine($"用户 {username} 的权限已更新");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"设置用户权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 设置用户对特定文件的权限
        /// </summary>
        public bool SetFilePermission(string username, string fileName, string permission)
        {
            try
            {
                var filter = Builders<UserFilePermissions>.Filter.Eq(x => x.Username, username);
                var existingPermissions = _permissionsCollection.Find(filter).FirstOrDefault();

                if (existingPermissions == null)
                {
                    // 创建新记录
                    existingPermissions = new UserFilePermissions
                    {
                        Username = username,
                        Permissions = new Dictionary<string, string>()
                    };
                }

                // 更新特定文件的权限
                existingPermissions.Permissions[fileName] = permission;
                existingPermissions.UpdatedAt = DateTime.Now;

                var replaceOptions = new ReplaceOptions { IsUpsert = true };
                _permissionsCollection.ReplaceOne(filter, existingPermissions, replaceOptions);

                System.Diagnostics.Debug.WriteLine($"用户 {username} 对文件 {fileName} 的权限已设置为: {permission}");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"设置文件权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 检查用户是否有特定文件的权限
        /// </summary>
        /// <param name="username">用户名</param>
        /// <param name="fileName">文件名</param>
        /// <param name="requiredPermission">需要的权限：R(读), W(写), O(所有者), X(执行)</param>
        /// <returns></returns>
        public bool CheckPermission(string username, string fileName, char requiredPermission)
        {
            try
            {
                var userPermissions = GetUserPermissions(username);
                if (userPermissions == null)
                    return false;

                if (!userPermissions.Permissions.ContainsKey(fileName))
                    return false;

                string permissions = userPermissions.Permissions[fileName];
                return permissions.Contains(requiredPermission);
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"检查权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 获取所有用户的文件权限
        /// </summary>
        public List<UserFilePermissions> GetAllUserPermissions()
        {
            try
            {
                return _permissionsCollection.Find(FilterDefinition<UserFilePermissions>.Empty).ToList();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取所有用户权限失败: {ex.Message}");
                return new List<UserFilePermissions>();
            }
        }

        /// <summary>
        /// 删除用户的所有文件权限
        /// </summary>
        public bool DeleteUserPermissions(string username)
        {
            try
            {
                var filter = Builders<UserFilePermissions>.Filter.Eq(x => x.Username, username);
                var result = _permissionsCollection.DeleteOne(filter);
                return result.DeletedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"删除用户权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 从所有用户的权限表中删除特定文件（文件删除时调用）
        /// </summary>
        public bool RemoveFileFromAllUsers(string fileName)
        {
            try
            {
                var allUsers = GetAllUserPermissions();
                int removedCount = 0;

                foreach (var userPerms in allUsers)
                {
                    if (userPerms.Permissions.ContainsKey(fileName))
                    {
                        userPerms.Permissions.Remove(fileName);
                        userPerms.UpdatedAt = DateTime.Now;

                        var filter = Builders<UserFilePermissions>.Filter.Eq(x => x.Username, userPerms.Username);
                        _permissionsCollection.ReplaceOne(filter, userPerms);
                        removedCount++;

                        System.Diagnostics.Debug.WriteLine($"已从用户 {userPerms.Username} 的权限表中删除文件: {fileName}");
                    }
                }

                System.Diagnostics.Debug.WriteLine($"文件 {fileName} 已从 {removedCount} 个用户的权限表中删除");
                return removedCount > 0;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"删除文件权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 管理员功能：删除用户的特定文件权限
        /// </summary>
        public bool RemoveUserFilePermission(string username, string fileName)
        {
            try
            {
                var filter = Builders<UserFilePermissions>.Filter.Eq(x => x.Username, username);
                var userPerms = _permissionsCollection.Find(filter).FirstOrDefault();

                if (userPerms == null || !userPerms.Permissions.ContainsKey(fileName))
                    return false;

                userPerms.Permissions.Remove(fileName);
                userPerms.UpdatedAt = DateTime.Now;
                _permissionsCollection.ReplaceOne(filter, userPerms);

                System.Diagnostics.Debug.WriteLine($"管理员删除权限: {username} -> {fileName}");
                return true;
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"删除用户文件权限失败: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// 管理员功能：为用户添加文件权限
        /// </summary>
        public bool AddUserFilePermission(string username, string fileName, string permission)
        {
            return SetFilePermission(username, fileName, permission);
        }

        /// <summary>
        /// 管理员功能：获取所有用户的所有权限（平铺格式）
        /// </summary>
        public List<(string Username, string FileName, string Permission)> GetAllPermissionsFlat()
        {
            var result = new List<(string Username, string FileName, string Permission)>();

            try
            {
                var allUsers = GetAllUserPermissions();
                foreach (var userPerms in allUsers)
                {
                    foreach (var perm in userPerms.Permissions)
                    {
                        result.Add((userPerms.Username, perm.Key, perm.Value));
                    }
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"获取所有权限失败: {ex.Message}");
            }

            return result;
        }

        /// <summary>
        /// 检查文件是否有属主（排除指定用户）
        /// 用于系统管理员删除文件时的权限检查
        /// </summary>
        /// <param name="fileName">文件名</param>
        /// <param name="excludeUsername">排除的用户名（通常是当前操作的系统管理员）</param>
        /// <returns>如果文件有其他用户拥有O权限，返回true</returns>
        public bool HasFileOwner(string fileName, string excludeUsername)
        {
            try
            {
                var allUsers = GetAllUserPermissions();
                
                foreach (var userPerms in allUsers)
                {
                    // 跳过排除的用户
                    if (userPerms.Username == excludeUsername)
                        continue;

                    // 检查这个用户是否对此文件有O权限
                    if (userPerms.Permissions.TryGetValue(fileName, out string permission))
                    {
                        if (permission.Contains('O'))
                        {
                            System.Diagnostics.Debug.WriteLine(
                                $"[文件属主检查] 文件 {fileName} 有属主: {userPerms.Username}");
                            return true; // 找到其他属主
                        }
                    }
                }

                System.Diagnostics.Debug.WriteLine(
                    $"[文件属主检查] 文件 {fileName} 没有其他属主（排除 {excludeUsername}）");
                return false; // 没有其他属主
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"检查文件属主失败: {ex.Message}");
                return false;
            }
        }
    }
}
