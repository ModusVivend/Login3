using System;

namespace Login3ServerWinForm
{
    /// <summary>
    /// 系统管理员文件删除权限示例
    /// 
    /// 权限规则：
    /// 1. 文件所有者（拥有O权限）可以删除自己的文件
    /// 2. 安全管理员可以删除任何文件（完整的用户管理和文件管理权限）
    /// 3. 系统管理员可以删除：
    ///    - 非属主文件（没有任何用户拥有O权限的文件）
    ///    - 自己创建的文件（自己拥有O权限）
    ///    - 但不能删除其他用户的属主文件
    /// 
    /// 测试场景：
    /// 用户 Alice（普通用户）创建 file_alice.txt
    /// 用户 Bob（普通用户）创建 file_bob.txt  
    /// 系统管理员 SysAdmin 创建 file_admin.txt
    /// 系统管理员创建 file_orphan.txt 然后撤销自己的O权限（非属主文件）
    /// 
    /// 删除测试：
    /// ✓ SysAdmin 删除 file_admin.txt    - 成功（自己的文件）
    /// ✓ SysAdmin 删除 file_orphan.txt   - 成功（非属主文件）
    /// ✗ SysAdmin 删除 file_alice.txt    - 失败（Alice是属主）
    /// ✗ SysAdmin 删除 file_bob.txt      - 失败（Bob是属主）
    /// ✓ Alice 删除 file_alice.txt       - 成功（自己的文件）
    /// ✗ Alice 删除 file_bob.txt         - 失败（不是所有者，也不是管理员）
    /// ✓ SecurityAdmin 删除任何文件 - 成功（安全管理员有完整权限）
    /// </summary>
    public class SystemAdminFilePermissionExample
    {
        private readonly FileManager _fileManager;
        private readonly DatabaseManager _databaseManager;
        private readonly UserFilePermissionsManager _permissionsManager;

        public SystemAdminFilePermissionExample(FileManager fileManager, DatabaseManager databaseManager)
        {
            _fileManager = fileManager;
            _databaseManager = databaseManager;
            _permissionsManager = new UserFilePermissionsManager();
        }

        /// <summary>
        /// 运行完整测试
        /// </summary>
        public void RunFullTest()
        {
            Console.WriteLine("╔════════════════════════════════════════════════════════════════╗");
            Console.WriteLine("║           系统管理员文件删除权限测试                          ║");
            Console.WriteLine("╚════════════════════════════════════════════════════════════════╝\n");

            try
            {
                // 1. 准备测试用户
                Console.WriteLine("=== 第1步：准备测试用户 ===");
                PrepareTestUsers();

                // 2. 创建测试文件
                Console.WriteLine("\n=== 第2步：创建测试文件 ===");
                var (aliceFile, bobFile, adminFile, orphanFile) = CreateTestFiles();

                // 3. 显示文件权限状态
                Console.WriteLine("\n=== 第3步：文件权限状态 ===");
                ShowFilePermissions(aliceFile, "file_alice.txt");
                ShowFilePermissions(bobFile, "file_bob.txt");
                ShowFilePermissions(adminFile, "file_admin.txt");
                ShowFilePermissions(orphanFile, "file_orphan.txt");

                // 4. 测试删除操作
                Console.WriteLine("\n=== 第4步：测试删除操作 ===");
                TestDeletions(aliceFile, bobFile, adminFile, orphanFile);

                Console.WriteLine("\n╔════════════════════════════════════════════════════════════════╗");
                Console.WriteLine("║                         测试完成                               ║");
                Console.WriteLine("╚════════════════════════════════════════════════════════════════╝");
            }
            catch (Exception ex)
            {
                Console.WriteLine($"\n❌ 测试过程中发生错误: {ex.Message}");
                Console.WriteLine($"   堆栈跟踪: {ex.StackTrace}");
            }
        }

        /// <summary>
        /// 准备测试用户
        /// </summary>
        private void PrepareTestUsers()
        {
            // 注意：这里假设用户已在 SQL Server 中创建
            // Alice - 普通用户 (UserType.NORMAL_USER = 0)
            // Bob   - 普通用户 (UserType.NORMAL_USER = 0)
            // SysAdmin - 系统管理员 (UserType.SYSTEM_ADMIN = 3)

            Console.WriteLine("✓ 测试用户：");
            Console.WriteLine("  - Alice: 普通用户");
            Console.WriteLine("  - Bob: 普通用户");
            Console.WriteLine("  - SysAdmin: 系统管理员");
        }

        /// <summary>
        /// 创建测试文件
        /// </summary>
        private (string aliceFile, string bobFile, string adminFile, string orphanFile) CreateTestFiles()
        {
            string aliceFileId = "";
            string bobFileId = "";
            string adminFileId = "";
            string orphanFileId = "";

            // Alice 创建文件
            if (_fileManager.CreateFile("file_alice.txt", "Alice的文件内容", "Alice", out aliceFileId))
            {
                Console.WriteLine("✓ Alice 创建文件: file_alice.txt");
            }

            // Bob 创建文件
            if (_fileManager.CreateFile("file_bob.txt", "Bob的文件内容", "Bob", out bobFileId))
            {
                Console.WriteLine("✓ Bob 创建文件: file_bob.txt");
            }

            // SysAdmin 创建文件
            if (_fileManager.CreateFile("file_admin.txt", "管理员的文件内容", "SysAdmin", out adminFileId))
            {
                Console.WriteLine("✓ SysAdmin 创建文件: file_admin.txt");
            }

            // 创建非属主文件（孤儿文件）
            if (_fileManager.CreateFile("file_orphan.txt", "无属主文件内容", "SysAdmin", out orphanFileId))
            {
                // 撤销 SysAdmin 的 O 权限，使其成为非属主文件
                _permissionsManager.SetFilePermission("SysAdmin", "file_orphan.txt", "RW");
                Console.WriteLine("✓ 创建非属主文件: file_orphan.txt (已撤销O权限)");
            }

            return (aliceFileId, bobFileId, adminFileId, orphanFileId);
        }

        /// <summary>
        /// 显示文件权限状态
        /// </summary>
        private void ShowFilePermissions(string fileId, string fileName)
        {
            Console.WriteLine($"\n文件: {fileName}");
            
            var allPerms = _permissionsManager.GetAllPermissionsFlat();
            bool hasOwner = false;
            string ownerName = "";

            foreach (var (username, file, perm) in allPerms)
            {
                if (file == fileName && perm.Contains('O'))
                {
                    hasOwner = true;
                    ownerName = username;
                    break;
                }
            }

            if (hasOwner)
            {
                Console.WriteLine($"  属主: {ownerName} (拥有O权限)");
                Console.WriteLine($"  文件类型: 属主文件");
            }
            else
            {
                Console.WriteLine($"  属主: 无");
                Console.WriteLine($"  文件类型: 非属主文件");
            }
        }

        /// <summary>
        /// 测试删除操作
        /// </summary>
        private void TestDeletions(string aliceFile, string bobFile, string adminFile, string orphanFile)
        {
            // 测试1: SysAdmin 删除自己的文件
            Console.WriteLine("\n测试1: SysAdmin 删除 file_admin.txt (自己的文件)");
            TestDelete(adminFile, "SysAdmin", "file_admin.txt", expectedSuccess: true, 
                reason: "系统管理员可以删除自己创建的文件");

            // 测试2: SysAdmin 删除非属主文件
            Console.WriteLine("\n测试2: SysAdmin 删除 file_orphan.txt (非属主文件)");
            TestDelete(orphanFile, "SysAdmin", "file_orphan.txt", expectedSuccess: true,
                reason: "系统管理员可以删除非属主文件");

            // 测试3: SysAdmin 删除 Alice 的文件（应该失败）
            Console.WriteLine("\n测试3: SysAdmin 删除 file_alice.txt (Alice的属主文件)");
            TestDelete(aliceFile, "SysAdmin", "file_alice.txt", expectedSuccess: false,
                reason: "系统管理员不能删除属主文件");

            // 测试4: SysAdmin 删除 Bob 的文件（应该失败）
            Console.WriteLine("\n测试4: SysAdmin 删除 file_bob.txt (Bob的属主文件)");
            TestDelete(bobFile, "SysAdmin", "file_bob.txt", expectedSuccess: false,
                reason: "系统管理员不能删除属主文件");

            // 测试5: Alice 删除自己的文件（应该成功）
            Console.WriteLine("\n测试5: Alice 删除 file_alice.txt (自己的文件)");
            TestDelete(aliceFile, "Alice", "file_alice.txt", expectedSuccess: true,
                reason: "文件所有者可以删除自己的文件");

            // 测试6: Alice 删除 Bob 的文件（应该失败）
            Console.WriteLine("\n测试6: Alice 删除 file_bob.txt (Bob的文件)");
            TestDelete(bobFile, "Alice", "file_bob.txt", expectedSuccess: false,
                reason: "普通用户不能删除其他用户的文件");
        }

        /// <summary>
        /// 测试单个删除操作
        /// </summary>
        private void TestDelete(string fileId, string username, string fileName, bool expectedSuccess, string reason)
        {
            if (string.IsNullOrEmpty(fileId))
            {
                Console.WriteLine($"  ⚠️  文件 {fileName} 不存在或已被删除，跳过测试");
                return;
            }

            bool result = _fileManager.DeleteFile(fileId, username);

            Console.WriteLine($"  用户: {username}");
            Console.WriteLine($"  文件: {fileName}");
            Console.WriteLine($"  预期: {(expectedSuccess ? "成功" : "失败")}");
            Console.WriteLine($"  实际: {(result ? "成功" : "失败")}");
            Console.WriteLine($"  原因: {reason}");

            if (result == expectedSuccess)
            {
                Console.WriteLine($"  ✓ 测试通过");
            }
            else
            {
                Console.WriteLine($"  ✗ 测试失败！预期 {(expectedSuccess ? "成功" : "失败")}，实际 {(result ? "成功" : "失败")}");
            }
        }
    }

    /// <summary>
    /// 测试运行器（可在 Program.cs 或 MainForm 中调用）
    /// </summary>
    public class SystemAdminFilePermissionTestRunner
    {
        public static void RunExample()
        {
            try
            {
                // 初始化管理器
                var mongoManager = new MongoDbManager("mongodb://localhost:27017", "LoginDB_DAC");
                if (!mongoManager.IsConnected)
                {
                    Console.WriteLine("❌ MongoDB 连接失败");
                    return;
                }

                var databaseManager = new DatabaseManager();
                if (!databaseManager.ConnectToDatabase())
                {
                    Console.WriteLine("❌ SQL Server 连接失败");
                    return;
                }

                var fileManager = new FileManager(mongoManager, "FileStorage");

                // 运行测试
                var example = new SystemAdminFilePermissionExample(fileManager, databaseManager);
                example.RunFullTest();
            }
            catch (Exception ex)
            {
                Console.WriteLine($"❌ 初始化失败: {ex.Message}");
            }
        }
    }
}
