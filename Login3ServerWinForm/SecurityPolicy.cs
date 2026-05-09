using System;
using System.Collections.Generic;
using System.Linq;

namespace Login3ServerWinForm
{
    public class PasswordPolicy
    {
        public int MinLength { get; set; } = 12;
        public bool RequireUppercase { get; set; } = true;
        public bool RequireLowercase { get; set; } = true;
        public bool RequireDigit { get; set; } = true;
        public bool RequireSpecial { get; set; } = true;
        public int MaxPasswordAgeDays { get; set; } = 90;

        public bool IsValid(string password)
        {
            if (string.IsNullOrEmpty(password) || password.Length < MinLength)
                return false;

            if (RequireUppercase && !HasUppercase(password)) return false;
            if (RequireLowercase && !HasLowercase(password)) return false;
            if (RequireDigit && !HasDigit(password)) return false;
            if (RequireSpecial && !HasSpecial(password)) return false;
            return true;
        }

        private static bool HasUppercase(string value) => value.Any(char.IsUpper);
        private static bool HasLowercase(string value) => value.Any(char.IsLower);
        private static bool HasDigit(string value) => value.Any(char.IsDigit);
        private static bool HasSpecial(string value) => value.Any(c => !char.IsLetterOrDigit(c));
    }

    public class UserLifecyclePolicy
    {
        public int MaxFailedAttempts { get; set; } = 3;
        public int LockoutMinutes { get; set; } = 30;
        public int InactivityDays { get; set; } = 180;
    }

    public class CryptoPolicy
    {
        public string HashAlgorithm { get; set; } = "SHA256";
        public bool UseOneTimePassword { get; set; } = true;
    }

    public enum AccessControlMode
    {
        DAC = 0,
        MAC = 1,
        HYBRID = 2
    }

    public class AccessPolicy
    {
        public AccessControlMode Mode { get; set; } = AccessControlMode.DAC;
        public bool DefaultDeny { get; set; } = true;
        public bool EnableCapability { get; set; } = true;
    }

    public enum CapabilityAction
    {
        Read = 0,
        Write = 1,
        Share = 2,
        Unshare = 3,
        TransferOwnership = 4
    }

    public class CapabilityToken
    {
        public string ResourceId { get; set; } = string.Empty;
        public string GrantedTo { get; set; } = string.Empty;
        public CapabilityAction Action { get; set; }
        public DateTime GrantedAt { get; set; } = DateTime.UtcNow;
        public DateTime? ExpiresAt { get; set; }
        public string Signature { get; set; } = string.Empty;

        public bool IsValidFor(string resourceId, string username, CapabilityAction action)
        {
            if (!string.Equals(ResourceId, resourceId, StringComparison.OrdinalIgnoreCase)) return false;
            if (!string.Equals(GrantedTo, username, StringComparison.OrdinalIgnoreCase)) return false;
            if (Action != action) return false;
            if (ExpiresAt.HasValue && ExpiresAt.Value < DateTime.UtcNow) return false;
            return true;
        }

        private string BuildPayload()
        {
            return $"{ResourceId}|{GrantedTo}|{(int)Action}|{GrantedAt:o}|{(ExpiresAt.HasValue ? ExpiresAt.Value.ToString("o") : "")}";
        }

        public void Sign(byte[] secretKey)
        {
            using var hmac = new System.Security.Cryptography.HMACSHA256(secretKey);
            byte[] hash = hmac.ComputeHash(System.Text.Encoding.UTF8.GetBytes(BuildPayload()));
            Signature = Convert.ToBase64String(hash);
        }

        public bool Verify(byte[] secretKey)
        {
            if (string.IsNullOrEmpty(Signature)) return false;
            using var hmac = new System.Security.Cryptography.HMACSHA256(secretKey);
            byte[] expectedHash = hmac.ComputeHash(System.Text.Encoding.UTF8.GetBytes(BuildPayload()));
            return string.Equals(Signature, Convert.ToBase64String(expectedHash), StringComparison.Ordinal);
        }
    }

    public class SecurityPolicy
    {
        public PasswordPolicy Password { get; set; } = new PasswordPolicy();
        public UserLifecyclePolicy UserLifecycle { get; set; } = new UserLifecyclePolicy();
        public CryptoPolicy Crypto { get; set; } = new CryptoPolicy();
        public AccessPolicy Access { get; set; } = new AccessPolicy();
        public List<CapabilityToken> CapabilityTokens { get; set; } = new List<CapabilityToken>();

        public void SetAccessMode(AccessControlMode mode) => Access.Mode = mode;
        public bool HasCapability(string resourceId, string username, CapabilityAction action)
        {
            return CapabilityTokens.Any(c => c.IsValidFor(resourceId, username, action));
        }
    }
}
