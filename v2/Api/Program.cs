using System.Security.Cryptography;
using System.Text.RegularExpressions;
using Login3.Contracts;
using Microsoft.Extensions.Caching.Memory;

var builder = WebApplication.CreateBuilder(args);
var folder = Environment.GetEnvironmentVariable("LOGIN3_DATA") ??
    Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Login3-v2");
Directory.CreateDirectory(folder);
var store = new AccountStore(Path.Combine(folder, "login3.db"));
if (!store.Initialize())
{
    var password = Environment.GetEnvironmentVariable("LOGIN3_ADMIN_PASSWORD");
    if (password is not { Length: >= 12 and <= 128 })
        throw new InvalidOperationException("首次启动请设置 LOGIN3_ADMIN_PASSWORD（12 至 128 个字符）。");
    if (!store.Create(new("admin", password), true))
        throw new InvalidOperationException("管理员初始化失败");
}
using var sessions = new MemoryCache(new MemoryCacheOptions { SizeLimit = 4096 });
var app = builder.Build();
app.Use(async (context, next) =>
{
    var header = context.Request.Headers.Authorization.ToString();
    if (header.StartsWith("Bearer ", StringComparison.Ordinal) &&
        sessions.TryGetValue<Session>(header.AsSpan(7), out var user))
    {
        context.Items["user"] = user;
        context.Items["token"] = header[7..];
    }
    await next();
});

app.MapPost("/register", IResult (Credentials input) =>
{
    if (input.Username is not { Length: >= 3 and <= 32 } ||
        !Regex.IsMatch(input.Username, @"\A[a-zA-Z0-9_\u4e00-\u9fff]+\z") ||
        input.Password is not { Length: >= 12 and <= 128 } || string.IsNullOrWhiteSpace(input.Password))
        return Results.BadRequest();
    return store.Create(input) ? Results.NoContent() : Results.Conflict();
});
app.MapPost("/login", IResult (Credentials input) =>
{
    if (input.Username is null || input.Password is not { Length: >= 12 and <= 128 } ||
        store.Authenticate(input) is not Session user) return Results.Unauthorized();
    var token = Convert.ToHexString(RandomNumberGenerator.GetBytes(32));
    sessions.Set(token, user, new MemoryCacheEntryOptions().SetSize(1)
        .SetAbsoluteExpiration(TimeSpan.FromMinutes(30)));
    return Results.Ok(new LoginResult(token, user));
});
app.MapPost("/logout", (HttpContext context) =>
{
    if (context.Items["token"] is string token) sessions.Remove(token);
    return Results.NoContent();
});

var admin = app.MapGroup("/admin");
admin.AddEndpointFilter(async (ctx, next) =>
{
    if (ctx.HttpContext.Items["user"] is not Session user) return Results.Unauthorized();
    if (!user.IsAdmin) return Results.StatusCode(403);
    return await next(ctx);
});
admin.MapGet("/pending", () => store.Pending());
admin.MapGet("/history", () => store.History());
admin.MapPost("/review/{id:long}", IResult (long id, Decision decision, HttpContext context) =>
    store.Review(((Session)context.Items["user"]!).Username, id, decision)
        ? Results.NoContent() : Results.Conflict());

app.Run("http://127.0.0.1:5187");
