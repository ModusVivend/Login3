using System;
using System.Security.Cryptography;
using System.Text;

namespace Login3ServerWinForm
{
    /// <summary>
    /// 统一认证执行器 — Lamport哈希链验证 + 存储哈希生成
    /// </summary>
    public class AuthService
    {
        /// <summary>
        /// Lamport哈希链验证。统一处理三种情况：
        /// 1. R为空 → 单次SHA1直接比较
        /// 2. N==0 → 哈希链耗尽，直接比较
        /// 3. 正常Lamport → H(clientHash) == storedHash
        /// </summary>
        public bool VerifyHash(string clientHash, UserInfo userInfo, out string reason)
        {
            reason = string.Empty;
            string storedHash = userInfo.Password;
            string r = userInfo.PasswordChallengeR;
            int n = userInfo.PasswordChallengeN;

            if (string.IsNullOrEmpty(r))
            {
                bool ok = clientHash.Equals(storedHash, StringComparison.OrdinalIgnoreCase);
                if (!ok) reason = "密码验证失败(单次哈希)";
                return ok;
            }

            if (n == 0)
            {
                bool ok = clientHash.Equals(storedHash, StringComparison.OrdinalIgnoreCase);
                if (!ok) reason = "密码验证失败(N=0)";
                return ok;
            }

            // Lamport: H(clientHash) == storedHash
            string hashed = ComputeSHA1(clientHash);
            bool verified = hashed.Equals(storedHash, StringComparison.OrdinalIgnoreCase);
            if (!verified) reason = "密码验证失败(Lamport)";
            return verified;
        }

        /// <summary>
        /// 对客户端发来的H^N进行再哈希，得到H^(N+1)用于存储
        /// </summary>
        public string HashForStorage(string clientHash)
        {
            return ComputeSHA1(clientHash);
        }

        private static string ComputeSHA1(string input)
        {
            using var sha1 = SHA1.Create();
            byte[] bytes = Encoding.UTF8.GetBytes(input);
            byte[] hash = sha1.ComputeHash(bytes);
            return BitConverter.ToString(hash).Replace("-", "").ToLowerInvariant();
        }
    }
}
