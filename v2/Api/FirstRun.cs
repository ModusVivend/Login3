internal static class FirstRun
{
    public static string? GetPassword()
    {
        string? configured = Environment.GetEnvironmentVariable("LOGIN3_ADMIN_PASSWORD");
        if (!string.IsNullOrEmpty(configured) || Console.IsInputRedirected ||
            Environment.GetEnvironmentVariable("LOGIN3_INTERACTIVE_SETUP") != "1")
            return configured;

        while (true)
        {
            Console.Write("首次启动，设置 admin 密码（12–128 个字符，输入不显示）> ");
            var password = ReadHidden();
            if (password.Length < 12 || password.Length > 128 || string.IsNullOrWhiteSpace(password))
                continue;
            Console.Write("再次输入密码 > ");
            if (password == ReadHidden()) return password;
            Console.WriteLine("两次输入不一致，请重新设置。");
        }
    }

    private static string ReadHidden()
    {
        var input = new System.Text.StringBuilder();
        while (true)
        {
            var key = Console.ReadKey(intercept: true);
            if (key.Key == ConsoleKey.Enter)
            {
                Console.WriteLine();
                return input.ToString();
            }
            if (key.Key == ConsoleKey.Backspace && input.Length > 0)
                input.Length--;
            else if (!char.IsControl(key.KeyChar))
                input.Append(key.KeyChar);
        }
    }
}
