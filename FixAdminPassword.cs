using System;
using System.Data.SqlClient;
using System.Security.Cryptography;
using System.Text;

class FixAdminPassword
{
    static void Main()
    {
        // 💡 可以修改这里来计算不同密码的SHA1哈希
        string[] passwords = { "admin123", "admin1234", "go123", "audit123" };
        
        Console.WriteLine("========================================");
        Console.WriteLine("密码SHA1哈希计算工具");
        Console.WriteLine("========================================");
        
        foreach (string pwd in passwords)
        {
            string hash = SHA1Hash(pwd);
            Console.WriteLine($"SHA1('{pwd}') = {hash}");
        }
        
        Console.WriteLine("========================================");
        Console.WriteLine();
        Console.WriteLine("如果需要修复数据库,请在SSMS中执行:");
        Console.WriteLine();
        Console.WriteLine("UPDATE Users");
        Console.WriteLine("SET Password = '<上面的哈希值>',");
        Console.WriteLine("    PasswordChallengeN = 0,");
        Console.WriteLine("    PasswordChallengeR = ''");
        Console.WriteLine("WHERE Username = 'admin'");
        Console.WriteLine("========================================");
        
        // 可选:也可以直接连接数据库更新
        Console.WriteLine();
        Console.Write("是否要连接数据库并更新admin用户?(Y/N): ");
        string input = Console.ReadLine();
        
        if (input?.ToUpper() == "Y")
        {
            UpdateAdminInDatabase();
        }
        
        Console.WriteLine("\n按任意键退出...");
        Console.ReadKey();
    }
    
    static void UpdateAdminInDatabase()
    {
        string connectionString = "Server=localhost;Database=Login3DB;Integrated Security=True;";
        string username = "admin";
        string plainPassword = "admin123";
        
        Console.WriteLine();
        Console.WriteLine("========================================");
        Console.WriteLine($"正在更新数据库中的 {username} 用户...");
        
        string passwordHash = SHA1Hash(plainPassword);
        Console.WriteLine($"密码哈希: {passwordHash}");
        
        try
        {
            using (var connection = new SqlConnection(connectionString))
            {
                connection.Open();
                Console.WriteLine("✓ 数据库连接成功!");
                
                string sql = @"UPDATE Users 
                              SET Password = @Password, 
                                  PasswordChallengeN = 0, 
                                  PasswordChallengeR = '' 
                              WHERE Username = @Username";
                
                using (var command = new SqlCommand(sql, connection))
                {
                    command.Parameters.AddWithValue("@Password", passwordHash);
                    command.Parameters.AddWithValue("@Username", username);
                    
                    int rowsAffected = command.ExecuteNonQuery();
                    
                    if (rowsAffected > 0)
                    {
                        Console.WriteLine("✓ 数据库更新成功!");
                        Console.WriteLine("========================================");
                        Console.WriteLine("现在可以使用以下信息登录:");
                        Console.WriteLine($"用户名: {username}");
                        Console.WriteLine($"密码: {plainPassword}");
                        Console.WriteLine("注意: 该用户现在使用单次哈希,不使用Lamport机制");
                        Console.WriteLine("修改密码后将自动切换到Lamport机制");
                        Console.WriteLine("========================================");
                    }
                    else
                    {
                        Console.WriteLine("✗ 更新失败 - 用户不存在");
                    }
                }
            }
        }
        catch (Exception ex)
        {
            Console.WriteLine($"✗ 错误: {ex.Message}");
        }
    }
        
        Console.WriteLine("\n按任意键退出...");
        Console.ReadKey();
    }
    
    static string SHA1Hash(string input)
    {
        using (SHA1 sha1 = SHA1.Create())
        {
            byte[] inputBytes = Encoding.UTF8.GetBytes(input);
            byte[] hashBytes = sha1.ComputeHash(inputBytes);
            
            StringBuilder sb = new StringBuilder();
            foreach (byte b in hashBytes)
            {
                sb.Append(b.ToString("x2"));
            }
            return sb.ToString();
        }
    }
}
