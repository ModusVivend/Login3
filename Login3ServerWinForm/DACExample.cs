using System;
using System.IO;

namespace Login3ServerWinForm
{
    /// <summary>
    /// 自主访问控制（DAC）使用示例
    /// </summary>
    public class DACExample
    {
        private MongoDbManager _mongoManager;

        public DACExample()
        {
            // 从配置文件加载MongoDB连接
            string connectionString = "mongodb://localhost:27017";
            string databaseName = "LoginDB_DAC";

            if (File.Exists("mongodb_config.txt"))
            {
                var lines = File.ReadAllLines("mongodb_config.txt");
                foreach (var line in lines)
                {
                    if (line.StartsWith("ConnectionString="))
                    {
                        connectionString = line.Split('=')[1].Trim();
                    }
                    else if (line.StartsWith("DatabaseName="))
                    {
                        databaseName = line.Split('=')[1].Trim();
                    }
                }
            }

            _mongoManager = new MongoDbManager(connectionString, databaseName);
        }

        /// <summary>
        /// 示例1: 创建资源并授权
        /// </summary>
        public void Example1_CreateAndGrantPermission()
        {
            Console.WriteLine("=== 示例1: 创建资源并授权 ===");

            // 用户alice创建一个文件资源
            string resourceId = "file_001";
            _mongoManager.CreateResource(resourceId, "机密文档.docx", ResourceType.File, "alice");

            // alice授予bob读取权限
            _mongoManager.GrantUserPermission(resourceId, "bob", AccessControlType.Read, "alice");

            // alice授予charlie读取和写入权限
            _mongoManager.GrantUserPermission(resourceId, "charlie", 
                AccessControlType.Read | AccessControlType.Write, "alice");

            // 检查权限
            Console.WriteLine($"Bob能读取? {_mongoManager.CheckPermission(resourceId, "bob", AccessControlType.Read)}");
            Console.WriteLine($"Bob能写入? {_mongoManager.CheckPermission(resourceId, "bob", AccessControlType.Write)}");
            Console.WriteLine($"Charlie能写入? {_mongoManager.CheckPermission(resourceId, "charlie", AccessControlType.Write)}");
        }

        /// <summary>
        /// 示例2: 权限传递（DAC核心特性）
        /// </summary>
        public void Example2_PermissionDelegation()
        {
            Console.WriteLine("\n=== 示例2: 权限传递 ===");

            string resourceId = "report_001";
            _mongoManager.CreateResource(resourceId, "销售报表", ResourceType.Report, "alice");

            // alice授予bob管理权限（包括授权给他人的权限）
            _mongoManager.GrantUserPermission(resourceId, "bob", 
                AccessControlType.Read | AccessControlType.Admin, "alice");

            // bob现在可以授权给charlie（权限传递）
            bool success = _mongoManager.GrantUserPermission(resourceId, "charlie", 
                AccessControlType.Read, "bob");

            Console.WriteLine($"Bob能否授权给Charlie? {success}");
            Console.WriteLine($"Charlie能读取? {_mongoManager.CheckPermission(resourceId, "charlie", AccessControlType.Read)}");
        }

        /// <summary>
        /// 示例3: 撤销权限
        /// </summary>
        public void Example3_RevokePermission()
        {
            Console.WriteLine("\n=== 示例3: 撤销权限 ===");

            string resourceId = "database_001";
            _mongoManager.CreateResource(resourceId, "用户数据库", ResourceType.Database, "admin");

            // 授予权限
            _mongoManager.GrantUserPermission(resourceId, "developer", 
                AccessControlType.Read | AccessControlType.Write, "admin");

            Console.WriteLine($"撤销前 - Developer能写入? {_mongoManager.CheckPermission(resourceId, "developer", AccessControlType.Write)}");

            // 撤销写入权限，保留读取权限
            _mongoManager.RevokeUserPermission(resourceId, "developer", AccessControlType.Write, "admin");

            Console.WriteLine($"撤销后 - Developer能写入? {_mongoManager.CheckPermission(resourceId, "developer", AccessControlType.Write)}");
            Console.WriteLine($"撤销后 - Developer能读取? {_mongoManager.CheckPermission(resourceId, "developer", AccessControlType.Read)}");
        }

        /// <summary>
        /// 示例4: 所有权转移
        /// </summary>
        public void Example4_TransferOwnership()
        {
            Console.WriteLine("\n=== 示例4: 所有权转移 ===");

            string resourceId = "api_001";
            _mongoManager.CreateResource(resourceId, "用户API", ResourceType.API, "alice");

            Console.WriteLine($"转移前 - 所有者: {_mongoManager.GetResourceACL(resourceId)?.Owner}");

            // alice将所有权转移给bob
            _mongoManager.TransferOwnership(resourceId, "bob", "alice");

            Console.WriteLine($"转移后 - 所有者: {_mongoManager.GetResourceACL(resourceId)?.Owner}");
            Console.WriteLine($"Bob能管理? {_mongoManager.CheckPermission(resourceId, "bob", AccessControlType.Admin)}");
        }

        /// <summary>
        /// 示例5: 公开资源
        /// </summary>
        public void Example5_PublicResource()
        {
            Console.WriteLine("\n=== 示例5: 公开资源 ===");

            string resourceId = "doc_001";
            _mongoManager.CreateResource(resourceId, "公司公告", ResourceType.File, "admin");

            // 设置为公开资源
            _mongoManager.SetResourcePublic(resourceId, true, "admin");

            // 任何人都可以读取公开资源
            Console.WriteLine($"匿名用户能读取? {_mongoManager.CheckPermission(resourceId, "anonymous", AccessControlType.Read)}");
            Console.WriteLine($"匿名用户能写入? {_mongoManager.CheckPermission(resourceId, "anonymous", AccessControlType.Write)}");
        }

        /// <summary>
        /// 示例6: 查询用户资源
        /// </summary>
        public void Example6_QueryUserResources()
        {
            Console.WriteLine("\n=== 示例6: 查询用户资源 ===");

            // 创建多个资源
            _mongoManager.CreateResource("file_alice_1", "Alice的文档1", ResourceType.File, "alice");
            _mongoManager.CreateResource("file_alice_2", "Alice的文档2", ResourceType.File, "alice");
            _mongoManager.CreateResource("file_bob_1", "Bob的文档1", ResourceType.File, "bob");

            // 查询alice拥有的资源
            var aliceResources = _mongoManager.GetUserOwnedResources("alice");
            Console.WriteLine($"Alice拥有的资源数: {aliceResources.Count}");
            foreach (var resource in aliceResources)
            {
                Console.WriteLine($"  - {resource.ResourceName} ({resource.ResourceType})");
            }

            // 授予alice访问bob的文档
            _mongoManager.GrantUserPermission("file_bob_1", "alice", AccessControlType.Read, "bob");

            // 查询alice可访问的所有资源
            var accessibleResources = _mongoManager.GetUserAccessibleResources("alice", AccessControlType.Read);
            Console.WriteLine($"\nAlice可访问的资源数: {accessibleResources.Count}");
        }

        /// <summary>
        /// 示例7: 审计日志
        /// </summary>
        public void Example7_AuditLogs()
        {
            Console.WriteLine("\n=== 示例7: 审计日志 ===");

            string resourceId = "sensitive_data";
            _mongoManager.CreateResource(resourceId, "敏感数据", ResourceType.Database, "admin");

            // 记录访问尝试
            _mongoManager.LogAccessAttempt("alice", resourceId, "敏感数据", "READ", true, "正常访问");
            _mongoManager.LogAccessAttempt("hacker", resourceId, "敏感数据", "READ", false, "权限不足，拒绝访问");

            // 查询审计日志
            var logs = _mongoManager.GetResourceAccessLogs(resourceId, 10);
            Console.WriteLine($"资源访问日志数: {logs.Count}");
            foreach (var log in logs)
            {
                Console.WriteLine($"  [{log.Timestamp:yyyy-MM-dd HH:mm:ss}] {log.Username} - {log.Action} - " +
                    $"{(log.AccessGranted ? "允许" : "拒绝")} - {log.Details}");
            }
        }

        /// <summary>
        /// 示例8: 复杂权限组合
        /// </summary>
        public void Example8_ComplexPermissions()
        {
            Console.WriteLine("\n=== 示例8: 复杂权限组合 ===");

            string resourceId = "project_folder";
            _mongoManager.CreateResource(resourceId, "项目文件夹", ResourceType.File, "project_manager");

            // 项目经理有全部权限（默认）
            // 开发人员有读、写、执行权限
            _mongoManager.GrantUserPermission(resourceId, "developer", 
                AccessControlType.Read | AccessControlType.Write | AccessControlType.Execute, "project_manager");

            // 测试人员只有读和执行权限
            _mongoManager.GrantUserPermission(resourceId, "tester", 
                AccessControlType.Read | AccessControlType.Execute, "project_manager");

            // 审计人员只有读权限
            _mongoManager.GrantUserPermission(resourceId, "auditor", 
                AccessControlType.Read, "project_manager");

            // 检查各用户权限
            Console.WriteLine($"Developer能写入? {_mongoManager.CheckPermission(resourceId, "developer", AccessControlType.Write)}");
            Console.WriteLine($"Tester能写入? {_mongoManager.CheckPermission(resourceId, "tester", AccessControlType.Write)}");
            Console.WriteLine($"Auditor能执行? {_mongoManager.CheckPermission(resourceId, "auditor", AccessControlType.Execute)}");
        }

        /// <summary>
        /// 示例9: 获取统计信息
        /// </summary>
        public void Example9_Statistics()
        {
            Console.WriteLine("\n=== 示例9: 统计信息 ===");
            Console.WriteLine(_mongoManager.GetStatistics());
        }

        /// <summary>
        /// 运行所有示例
        /// </summary>
        public void RunAllExamples()
        {
            if (!_mongoManager.IsConnected)
            {
                Console.WriteLine("错误: MongoDB未连接，请确保MongoDB服务正在运行");
                return;
            }

            try
            {
                Example1_CreateAndGrantPermission();
                Example2_PermissionDelegation();
                Example3_RevokePermission();
                Example4_TransferOwnership();
                Example5_PublicResource();
                Example6_QueryUserResources();
                Example7_AuditLogs();
                Example8_ComplexPermissions();
                Example9_Statistics();

                Console.WriteLine("\n=== 所有示例执行完成 ===");
            }
            catch (Exception ex)
            {
                Console.WriteLine($"示例执行失败: {ex.Message}");
            }
        }
    }
}
