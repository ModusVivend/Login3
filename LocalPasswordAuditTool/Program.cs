using System.Collections.Concurrent;
using System.Diagnostics;
using System.IO;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;

namespace LocalPasswordAuditTool;

public enum AttemptResult
{
    Success,
    Failed,
    Error
}

public sealed record AttemptLog(
    string CandidatePassword,
    DateTimeOffset StartTime,
    long DurationMs,
    AttemptResult Result,
    string Response,
    int N,
    string R,
    string StrengthLevel,
    int StrengthScore,
    string Issues
);

public static class PasswordStrengthEvaluator
{
    public static (int Score, string Level, List<string> Issues) Evaluate(string password)
    {
        var issues = new List<string>();
        int score = 0;

        if (string.IsNullOrWhiteSpace(password))
        {
            issues.Add("空密码");
            return (0, "Very Weak", issues);
        }

        if (password.Length >= 8) score++; else issues.Add("长度<8");
        if (password.Length >= 12) score++; else issues.Add("建议长度>=12");
        if (password.Any(char.IsLower)) score++; else issues.Add("缺少小写字母");
        if (password.Any(char.IsUpper)) score++; else issues.Add("缺少大写字母");
        if (password.Any(char.IsDigit)) score++; else issues.Add("缺少数字");
        if (password.Any(ch => !char.IsLetterOrDigit(ch))) score++; else issues.Add("缺少特殊字符");

        string level = score switch
        {
            <= 2 => "Very Weak",
            3 => "Weak",
            4 => "Medium",
            5 => "Strong",
            _ => "Very Strong"
        };

        return (score, level, issues);
    }
}

public static class LamportHasher
{
    public static string Sha1HexLower(string input)
    {
        using var sha1 = SHA1.Create();
        byte[] bytes = Encoding.UTF8.GetBytes(input);
        byte[] hash = sha1.ComputeHash(bytes);
        return BitConverter.ToString(hash).Replace("-", "").ToLowerInvariant();
    }

    public static string HashNTimes(string input, int times)
    {
        string result = input;
        for (int i = 0; i < times; i++)
        {
            result = Sha1HexLower(result);
        }

        return result;
    }

    public static string BuildClientLoginHash(string plainPassword, string r, int n)
    {
        string seed = plainPassword + r;
        return HashNTimes(seed, n);
    }
}

public sealed class LoginProtocolClient : IDisposable
{
    private readonly string _host;
    private readonly int _port;

    public LoginProtocolClient(string host, int port)
    {
        _host = host;
        _port = port;
    }

    public async Task<(int N, string R)> GetChallengesAsync(string username)
    {
        string cmd = $"GET_LOGIN_CHALLENGES|{username}\n";
        string response = await SendAndReceiveAsync(cmd);

        var parts = response.Trim().Split('|', StringSplitOptions.RemoveEmptyEntries);
        if (parts.Length < 3 || !parts[0].Equals("CHALLENGES", StringComparison.OrdinalIgnoreCase))
        {
            throw new InvalidOperationException($"获取挑战值失败: {response}");
        }

        if (!int.TryParse(parts[1], out int n))
        {
            throw new InvalidOperationException($"挑战值N无效: {response}");
        }

        string r = parts[2];
        return (n, r);
    }

    public async Task<string> LoginAsync(string username, string clientHash)
    {
        string cmd = $"LOGIN|{username}|{clientHash}\n";
        return await SendAndReceiveAsync(cmd);
    }

    private async Task<string> SendAndReceiveAsync(string command)
    {
        using var client = new TcpClient();
        await client.ConnectAsync(_host, _port);

        await using NetworkStream stream = client.GetStream();

        byte[] request = Encoding.UTF8.GetBytes(command);
        await stream.WriteAsync(request);

        var buffer = new byte[8192];
        var sb = new StringBuilder();

        while (true)
        {
            int read = await stream.ReadAsync(buffer);
            if (read <= 0) break;

            sb.Append(Encoding.UTF8.GetString(buffer, 0, read));

            if (sb.ToString().Contains("\n\n", StringComparison.Ordinal))
                break;
        }

        return sb.ToString().Trim();
    }

    public void Dispose()
    {
    }
}

public static class CsvWriter
{
    public static async Task WriteAsync(string path, IEnumerable<AttemptLog> logs)
    {
        var sb = new StringBuilder();
        sb.AppendLine("Password,StartTime,DurationMs,Result,Response,N,R,StrengthLevel,StrengthScore,Issues");

        foreach (var item in logs)
        {
            sb.AppendLine(string.Join(",",
                Esc(item.CandidatePassword),
                item.StartTime.ToString("O"),
                item.DurationMs,
                item.Result,
                Esc(item.Response),
                item.N,
                Esc(item.R),
                item.StrengthLevel,
                item.StrengthScore,
                Esc(item.Issues)
            ));
        }

        await File.WriteAllTextAsync(path, sb.ToString(), Encoding.UTF8);
    }

    private static string Esc(string value)
    {
        if (value.Contains('"')) value = value.Replace("\"", "\"\"");
        if (value.Contains(',') || value.Contains('"') || value.Contains('\n')) return $"\"{value}\"";
        return value;
    }
}

public sealed record RunConfig(
    string Host,
    int Port,
    string Username,
    string InputFile,
    string OutputFile,
    bool StopOnSuccess,
    int MaxConcurrency,
    bool Deduplicate,
    bool UseCommonPasswords,
    string? HotCacheFile
);

public sealed record AuditProgress(int Completed, int? Total, int? Percent);

public sealed class AuditRunner
{
    private static readonly string[] CommonPasswords =
    {
        "123456",
        "123456789",
        "12345678",
        "password",
        "qwerty",
        "1234567",
        "111111",
        "123123",
        "abc123",
        "1234",
        "admin",
        "letmein",
        "welcome",
        "admin123",
        "login123",
        "P@ssw0rd",
        "1q2w3e4r",
        "iloveyou",
        "000000"
    };

    public async Task<List<AttemptLog>> RunAsync(
        RunConfig config,
        IProgress<AuditProgress> progress,
        Action<string> logLine,
        CancellationToken cancellationToken)
    {
        EnsureInputFileExists(config.InputFile, logLine);

        var logs = new ConcurrentBag<AttemptLog>();

        logLine($"目标用户: {config.Username}");
        logLine($"字典文件: {config.InputFile}");
        logLine($"并发数: {config.MaxConcurrency}");
        logLine($"去重: {(config.Deduplicate ? "启用" : "关闭")}");
        logLine($"常见密码优先: {(config.UseCommonPasswords ? "启用" : "关闭")}");

        var hotCache = LoadHotCache(config.HotCacheFile, logLine);

        logLine("开始本地测试（仅限你自己的测试环境）...");

        int completed = 0;
        int total = CountCandidates(config, hotCache, logLine, cancellationToken);
        progress.Report(new AuditProgress(0, total, 0));

        var semaphore = new SemaphoreSlim(Math.Max(1, config.MaxConcurrency));
        var tasks = new List<Task>();
        bool stopRequested = false;

        foreach (var pwd in EnumerateCandidates(config, hotCache, logLine, cancellationToken))
        {
            cancellationToken.ThrowIfCancellationRequested();

            if (stopRequested && config.StopOnSuccess)
            {
                break;
            }

            await semaphore.WaitAsync(cancellationToken);

            var task = Task.Run(async () =>
            {
                try
                {
                    var result = await AttemptOnceAsync(config, pwd, cancellationToken);
                    logs.Add(result.Log);

                    int current = Interlocked.Increment(ref completed);
                    int percent = ToPercent(current, total);
                    progress.Report(new AuditProgress(current, total, percent));
                    logLine(result.Line);

                    if (result.Log.Result == AttemptResult.Success && config.StopOnSuccess)
                    {
                        stopRequested = true;
                    }
                }
                catch (Exception ex)
                {
                    int current = Interlocked.Increment(ref completed);
                    int percent = ToPercent(current, total);
                    progress.Report(new AuditProgress(current, total, percent));
                    logLine($"[ERROR  ] {pwd} -> {ex.Message}");
                }
                finally
                {
                    semaphore.Release();
                }
            }, cancellationToken);

            tasks.Add(task);

            if (tasks.Count >= config.MaxConcurrency * 4)
            {
                var finished = await Task.WhenAny(tasks);
                tasks.Remove(finished);
            }
        }

        await Task.WhenAll(tasks);

        progress.Report(new AuditProgress(completed, total, ToPercent(completed, total)));
        await CsvWriter.WriteAsync(config.OutputFile, logs.OrderBy(x => x.StartTime));
        logLine($"日志已输出到: {config.OutputFile}");

        return logs.ToList();
    }

    private static IEnumerable<string> EnumerateCandidates(
        RunConfig config,
        IReadOnlyList<string> hotCache,
        Action<string> logLine,
        CancellationToken token)
    {
        var seen = config.Deduplicate ? new HashSet<string>(StringComparer.Ordinal) : null;

        foreach (var pwd in GeneratePriorityCandidates(config.Username, config.UseCommonPasswords, hotCache))
        {
            token.ThrowIfCancellationRequested();
            if (TryAccept(pwd, seen))
            {
                yield return pwd;
            }
        }

        foreach (var line in File.ReadLines(config.InputFile))
        {
            token.ThrowIfCancellationRequested();
            var pwd = line.Trim();
            if (string.IsNullOrWhiteSpace(pwd) || pwd.StartsWith('#'))
            {
                continue;
            }

            if (TryAccept(pwd, seen))
            {
                yield return pwd;
            }
        }
    }

    private static int ToPercent(int completed, int total)
    {
        if (total <= 0) return 0;
        return (int)Math.Clamp((double)completed / total * 100, 0, 100);
    }

    private static int CountCandidates(
        RunConfig config,
        IReadOnlyList<string> hotCache,
        Action<string> logLine,
        CancellationToken token)
    {
        logLine("统计总数中...");
        var seen = config.Deduplicate ? new HashSet<string>(StringComparer.Ordinal) : null;
        int total = 0;

        foreach (var pwd in GeneratePriorityCandidates(config.Username, config.UseCommonPasswords, hotCache))
        {
            token.ThrowIfCancellationRequested();
            if (TryAccept(pwd, seen))
            {
                total++;
            }
        }

        foreach (var line in File.ReadLines(config.InputFile))
        {
            token.ThrowIfCancellationRequested();
            var pwd = line.Trim();
            if (string.IsNullOrWhiteSpace(pwd) || pwd.StartsWith('#'))
            {
                continue;
            }

            if (TryAccept(pwd, seen))
            {
                total++;
            }
        }

        logLine($"总数统计完成: {total}");
        return total;
    }

    private static IEnumerable<string> GeneratePriorityCandidates(
        string username,
        bool includeCommon,
        IEnumerable<string> hotCache)
    {
        var list = new List<string>();

        foreach (var hot in hotCache)
        {
            list.Add(hot);
        }

        string user = username.Trim();
        if (!string.IsNullOrWhiteSpace(user))
        {
            string lower = user.ToLowerInvariant();
            string upper = user.ToUpperInvariant();
            string capitalized = char.ToUpperInvariant(lower[0]) + lower[1..];

            list.Add(user);
            list.Add(lower);
            list.Add(upper);
            list.Add(capitalized);

            string[] suffixes = { "123", "1234", "12345", "123456", "@123", "2024", "2025", "2026" };
            foreach (var suffix in suffixes)
            {
                list.Add(user + suffix);
                list.Add(lower + suffix);
                list.Add(capitalized + suffix);
            }

            string[] prefixes = { "!", "@", "#" };
            foreach (var prefix in prefixes)
            {
                list.Add(prefix + user);
                list.Add(prefix + lower);
            }
        }

        if (includeCommon)
        {
            list.AddRange(CommonPasswords);
        }

        foreach (var item in list)
        {
            yield return item;
        }
    }

    private static IReadOnlyList<string> LoadHotCache(string? path, Action<string> logLine)
    {
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            return Array.Empty<string>();
        }

        var list = new List<string>();
        foreach (var line in File.ReadLines(path))
        {
            var value = line.Trim();
            if (string.IsNullOrWhiteSpace(value) || value.StartsWith('#')) continue;
            list.Add(value);
        }

        if (list.Count > 0)
        {
            logLine($"热词缓存加载: {list.Count} 条");
        }

        return list;
    }

    private static void UpdateHotCache(string? path, string pwd, Action<string> logLine)
    {
        if (string.IsNullOrWhiteSpace(path)) return;
        string? dir = Path.GetDirectoryName(path);
        if (!string.IsNullOrWhiteSpace(dir))
        {
            Directory.CreateDirectory(dir);
        }

        var lines = new List<string>();
        if (File.Exists(path))
        {
            lines.AddRange(File.ReadLines(path).Where(x => !string.IsNullOrWhiteSpace(x)));
        }

        lines.RemoveAll(x => string.Equals(x.Trim(), pwd, StringComparison.OrdinalIgnoreCase));
        lines.Insert(0, pwd);

        const int max = 200;
        if (lines.Count > max)
        {
            lines = lines.Take(max).ToList();
        }

        File.WriteAllLines(path, lines);
        logLine($"热词缓存更新: {pwd}");
    }

    private static bool TryAccept(string pwd, HashSet<string>? seen)
    {
        if (seen is null) return true;
        return seen.Add(pwd);
    }

    private static async Task<(AttemptLog Log, string Line)> AttemptOnceAsync(
        RunConfig config,
        string pwd,
        CancellationToken token)
    {
        var started = DateTimeOffset.Now;
        var sw = Stopwatch.StartNew();
        int n = -1;
        string r = string.Empty;

        try
        {
            using var client = new LoginProtocolClient(config.Host, config.Port);
            (n, r) = await client.GetChallengesAsync(config.Username);
            string clientHash = LamportHasher.BuildClientLoginHash(pwd, r, n);
            string response = await client.LoginAsync(config.Username, clientHash);

            sw.Stop();
            var (score, level, issues) = PasswordStrengthEvaluator.Evaluate(pwd);
            AttemptResult result = response.StartsWith("SUCCESS|", StringComparison.OrdinalIgnoreCase)
                ? AttemptResult.Success
                : AttemptResult.Failed;

            var log = new AttemptLog(
                pwd,
                started,
                sw.ElapsedMilliseconds,
                result,
                response,
                n,
                r,
                level,
                score,
                string.Join('|', issues)
            );

            string line = FormatAttemptLine(pwd, result, response, sw.ElapsedMilliseconds);
            return (log, line);
        }
        catch (Exception ex)
        {
            sw.Stop();
            var (score, level, issues) = PasswordStrengthEvaluator.Evaluate(pwd);
            var log = new AttemptLog(
                pwd,
                started,
                sw.ElapsedMilliseconds,
                AttemptResult.Error,
                ex.Message,
                n,
                r,
                level,
                score,
                string.Join('|', issues)
            );

            string line = FormatAttemptLine(pwd, AttemptResult.Error, ex.Message, sw.ElapsedMilliseconds);
            return (log, line);
        }
    }

    private static string FormatAttemptLine(string pwd, AttemptResult result, string response, long ms)
    {
        return result switch
        {
            AttemptResult.Success => $"[SUCCESS] {pwd} -> {response} ({ms}ms)",
            AttemptResult.Failed => $"[FAILED ] {pwd} -> {response} ({ms}ms)",
            _ => $"[ERROR  ] {pwd} -> {response} ({ms}ms)"
        };
    }

    private static void EnsureInputFileExists(string inputFile, Action<string> logLine)
    {
        if (File.Exists(inputFile))
        {
            return;
        }

        string? dir = Path.GetDirectoryName(inputFile);
        if (!string.IsNullOrWhiteSpace(dir))
        {
            Directory.CreateDirectory(dir);
        }

        var template = new[]
        {
            "# 密码字典模板：每行一个候选密码",
            "123456",
            "admin123",
            "qwerty",
            "P@ssw0rd"
        };

        File.WriteAllLines(inputFile, template);
        logLine($"未找到密码文件，已自动创建模板: {inputFile}");
        logLine("请按需编辑后重新运行，或保留模板继续测试。");
    }
}
