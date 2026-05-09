-- ==========================================
-- Login3 最小权限数据库账户创建脚本
-- 在 SSMS (HOS实例) 中执行
-- ==========================================

-- 1. 创建只读登录（仅限LoginDB）
USE LoginDB;
GO

IF NOT EXISTS (SELECT * FROM sys.server_principals WHERE name = 'login3_reader')
BEGIN
    CREATE LOGIN login3_reader WITH PASSWORD = 'Login3Reader_2024!#', CHECK_POLICY = ON;
END
GO

-- 2. 创建只读用户
IF NOT EXISTS (SELECT * FROM sys.database_principals WHERE name = 'login3_reader')
BEGIN
    CREATE USER login3_reader FOR LOGIN login3_reader;
END
GO

-- 3. 授予最小读取权限
GRANT SELECT ON dbo.Users TO login3_reader;
GRANT SELECT ON dbo.AuditLogs TO login3_reader;
GO

-- ==========================================
-- 使用说明：
-- 1. 修改 db_config.txt 添加:
--    readonly_username=login3_reader
--    readonly_password=Login3Reader_2024!#
--    readonly_useWindowsAuth=false
-- 2. 重启服务器即可使用只读连接
-- ==========================================
