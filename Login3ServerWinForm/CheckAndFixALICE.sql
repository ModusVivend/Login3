-- 检查 ALICE 用户的当前状态
SELECT Username, UserType, PasswordChallengeN, PasswordChallengeR, 
       LEN(Password) as PasswordLength, Email, Phone, ApprovalStatus
FROM Users 
WHERE Username = 'ALICE';

-- 如果 ALICE 的挑战值为空或0，修复它
-- 假设 ALICE 的密码已经存在，我们只需要设置挑战值
UPDATE Users
SET PasswordChallengeN = 1000,
    PasswordChallengeR = CONVERT(VARCHAR(32), NEWID()),  -- 生成新的随机 R 值
    UserType = 3  -- 设置为系统管理员 (SYSTEM_ADMIN = 3)
WHERE Username = 'ALICE' 
  AND (PasswordChallengeN IS NULL OR PasswordChallengeN = 0 OR PasswordChallengeR IS NULL OR PasswordChallengeR = '');

-- 再次检查修复后的状态
SELECT Username, UserType, PasswordChallengeN, PasswordChallengeR, 
       LEN(Password) as PasswordLength, Email, Phone, ApprovalStatus
FROM Users 
WHERE Username = 'ALICE';
