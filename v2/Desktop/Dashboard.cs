using System.Net;
using System.Net.Http.Headers;
using System.Net.Http.Json;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Login3.Contracts;

namespace Login3.Desktop;

public partial class Dashboard : ObservableObject
{
    readonly HttpClient api = new() { BaseAddress = new("http://127.0.0.1:5187"), Timeout = TimeSpan.FromSeconds(10) };
    [ObservableProperty] string username = "";
    [ObservableProperty] string password = "";
    [ObservableProperty] string message = "";
    [ObservableProperty] bool busy;
    [ObservableProperty] Applicant[] pending = [];
    [ObservableProperty] string[] history = [];
    [ObservableProperty, NotifyPropertyChangedFor(nameof(HasSelection))] Applicant? selected;
    [ObservableProperty, NotifyPropertyChangedFor(nameof(Admin), nameof(Member), nameof(SignedIn), nameof(Identity))]
    Session? current;

    public bool HasSelection => Selected != null;
    public bool Admin => Current?.IsAdmin == true;
    public bool Member => Current?.IsAdmin == false;
    public bool SignedIn => Current != null;
    public string Identity => Current?.Username ?? "尚未登录";

    async Task Run(Func<Task> action)
    {
        if (Busy) return;
        Busy = true;
        Message = "";
        try { await action(); }
        catch (HttpRequestException ex) when (ex.StatusCode == HttpStatusCode.Unauthorized)
        {
            Message = SignedIn ? "会话已过期，请重新登录。" : "账户未通过审批或登录信息有误。";
            Clear();
        }
        catch (HttpRequestException ex) when (ex.StatusCode == HttpStatusCode.Conflict)
        {
            Message = SignedIn ? "申请已变更，请刷新列表。" : "用户名已存在。";
        }
        catch (HttpRequestException ex) when (ex.StatusCode == HttpStatusCode.BadRequest)
        {
            Message = "用户名限 3–32 位中文、英文、数字或下划线，密码限 12–128 位。";
        }
        catch (Exception ex) when (ex is HttpRequestException or TaskCanceledException or System.Text.Json.JsonException)
        {
            Message = "请求未完成，请检查本机服务并刷新确认结果。";
        }
        finally { Busy = false; Password = ""; }
    }

    [RelayCommand]
    Task Register() => Run(async () =>
    {
        using var response = await api.PostAsJsonAsync("/register", new Credentials(Username, Password));
        response.EnsureSuccessStatusCode();
        Message = "申请已提交，请等待管理员审批。";
    });

    [RelayCommand]
    Task Login() => Run(async () =>
    {
        using var response = await api.PostAsJsonAsync("/login", new Credentials(Username, Password));
        response.EnsureSuccessStatusCode();
        var result = await response.Content.ReadFromJsonAsync<LoginResult>() ?? throw new HttpRequestException();
        api.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", result.Token);
        Current = result.User;
        if (Admin) await Load();
    });

    async Task Load()
    {
        Selected = null;
        Pending = await api.GetFromJsonAsync<Applicant[]>("/admin/pending") ?? [];
        var entries = await api.GetFromJsonAsync<AuditEntry[]>("/admin/history") ?? [];
        History = entries.Select(x => $"{x.Utc}   {x.Actor}   {(x.Action == "approved" ? "通过" : "拒绝")}   {x.Username}").ToArray();
        Message = $"待审批 {Pending.Length} 人";
    }

    [RelayCommand] Task Refresh() => Run(Load);
    [RelayCommand] Task Approve() => Review(true);
    [RelayCommand] Task Reject() => Review(false);

    Task Review(bool approve) => Run(async () =>
    {
        if (Selected is not Applicant user) return;
        using var response = await api.PostAsJsonAsync($"/admin/review/{user.Id}", new Decision(user.Version, approve));
        response.EnsureSuccessStatusCode();
        await Load();
    });

    void Clear()
    {
        api.DefaultRequestHeaders.Authorization = null;
        Current = null;
        Selected = null;
        Pending = [];
        History = [];
        Username = "";
    }

    [RelayCommand]
    Task Logout() => Run(async () =>
    {
        try
        {
            using var response = await api.PostAsync("/logout", null);
            response.EnsureSuccessStatusCode();
        }
        finally { Clear(); }
    });
}
