#include "pch.h"
#include "framework.h"
#include "Login3.h"
#include "VerifyEmailCodeDlg.h"
#include "afxdialogex.h"
#include "SmtpManager.h"  // 添加 SMTP 管理器头文件

// 用于应用程序"关于"菜单项的 CAboutDlg 对话框

namespace {
    class CAboutDlg : public CDialogEx
    {
    public:
        CAboutDlg() : CDialogEx(IDD_ABOUTBOX) {}

    protected:
        virtual void DoDataExchange(CDataExchange* pDX) { CDialogEx::DoDataExchange(pDX); }

    protected:
        DECLARE_MESSAGE_MAP()
    };

    BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
    END_MESSAGE_MAP()
}



// CVerifyEmailCodeDlg 对话框

IMPLEMENT_DYNAMIC(CVerifyEmailCodeDlg, CDialogEx)

CVerifyEmailCodeDlg::CVerifyEmailCodeDlg(CWnd* pParent /*=nullptr*/)
    : CDialogEx(IDD_VERIFY_EMAIL_CODE_DIALOG, pParent),
    m_smtpManager(nullptr),
    m_isVerified(false),
    m_countdownSeconds(60),
    m_timerId(0),
    m_hIcon(AfxGetApp()->LoadIcon(IDR_MAINFRAME))
{
}

CVerifyEmailCodeDlg::CVerifyEmailCodeDlg(CWnd* pParent, SmtpManager* smtpManager, const std::string& username, const std::string& email)
    : CDialogEx(IDD_VERIFY_EMAIL_CODE_DIALOG, pParent),
    m_smtpManager(smtpManager),
    m_username(username),
    m_email(email),
    m_isVerified(false),
    m_countdownSeconds(60),
    m_timerId(0),
    m_hIcon(AfxGetApp()->LoadIcon(IDR_MAINFRAME))
{
}

CVerifyEmailCodeDlg::~CVerifyEmailCodeDlg()
{
    // 确保定时器被清理
    if (m_timerId != 0) {
        KillTimer(m_timerId);
    }
}

void CVerifyEmailCodeDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_EDIT_VERIFICATION_CODE, m_editVerificationCode);
    DDX_Control(pDX, IDC_BTN_RESEND_CODE, m_btnResendCode);
    DDX_Control(pDX, IDC_STATIC_COUNTDOWN, m_staticCountdown);
    DDX_Control(pDX, IDC_STATIC_EMAIL_HINT, m_staticEmailHint);
}

BEGIN_MESSAGE_MAP(CVerifyEmailCodeDlg, CDialogEx)
    ON_WM_SYSCOMMAND()
    ON_WM_PAINT()
    ON_WM_QUERYDRAGICON()
    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_BN_CLICKED(IDC_BTN_RESEND_CODE, &CVerifyEmailCodeDlg::OnBnClickedBtnResendCode)
    ON_BN_CLICKED(IDOK, &CVerifyEmailCodeDlg::OnBnClickedOk)
END_MESSAGE_MAP()


// CVerifyEmailCodeDlg 消息处理程序

BOOL CVerifyEmailCodeDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    // 将"关于..."菜单项添加到系统菜单中。
    // IDM_ABOUTBOX 必须在系统命令范围内。
    ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
    ASSERT(IDM_ABOUTBOX < 0xF000);

    CMenu* pSysMenu = GetSystemMenu(FALSE);
    if (pSysMenu != nullptr)
    {
        BOOL bNameValid;
        CString strAboutMenu;
        bNameValid = strAboutMenu.LoadString(IDS_ABOUTBOX);
        ASSERT(bNameValid);
        if (!strAboutMenu.IsEmpty())
        {
            pSysMenu->AppendMenu(MF_SEPARATOR);
            pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
        }
    }

    // 设置此对话框的图标
    SetIcon(m_hIcon, TRUE);            // 设置大图标
    SetIcon(m_hIcon, FALSE);           // 设置小图标

    // 设置窗口标题
    SetWindowText(_T("邮箱验证码验证"));

    // 设置邮箱提示信息
    CString emailHint;
    if (!m_email.empty()) {
        emailHint.Format(_T("验证码已发送至邮箱：%s"), CString(m_email.c_str()));
    }
    else {
        emailHint = _T("验证码已发送至您的邮箱");
    }
    m_staticEmailHint.SetWindowText(emailHint);

    // 禁用重新发送按钮，并开始倒计时
    EnableResendButton(false);
    StartCountdown();

    // 设置焦点到验证码输入框
    m_editVerificationCode.SetFocus();
    m_editVerificationCode.SetLimitText(6); // 限制输入6位数字

    return FALSE;  // 返回 FALSE 因为我们已经设置了焦点
}

void CVerifyEmailCodeDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
    if ((nID & 0xFFF0) == IDM_ABOUTBOX)
    {
        CAboutDlg dlgAbout;
        dlgAbout.DoModal();
    }
    else
    {
        CDialogEx::OnSysCommand(nID, lParam);
    }
}

void CVerifyEmailCodeDlg::OnPaint()
{
    if (IsIconic())
    {
        CPaintDC dc(this); // 用于绘制的设备上下文

        SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

        // 使图标在工作区矩形中居中
        int cxIcon = GetSystemMetrics(SM_CXICON);
        int cyIcon = GetSystemMetrics(SM_CYICON);
        CRect rect;
        GetClientRect(&rect);
        int x = (rect.Width() - cxIcon + 1) / 2;
        int y = (rect.Height() - cyIcon + 1) / 2;

        // 绘制图标
        dc.DrawIcon(x, y, m_hIcon);
    }
    else
    {
        CDialogEx::OnPaint();
    }
}

HCURSOR CVerifyEmailCodeDlg::OnQueryDragIcon()
{
    return static_cast<HCURSOR>(m_hIcon);
}

void CVerifyEmailCodeDlg::OnDestroy()
{
    // 清理定时器
    if (m_timerId != 0) {
        KillTimer(m_timerId);
        m_timerId = 0;
    }
    CDialogEx::OnDestroy();
}

void CVerifyEmailCodeDlg::OnBnClickedBtnResendCode()
{
    // 禁用按钮并重新开始倒计时
    EnableResendButton(false);
    m_countdownSeconds = 60;
    UpdateCountdownDisplay();
    StartCountdown();

    // 重新发送验证码
    if (m_smtpManager && !m_email.empty() && !m_username.empty()) {
        // 发送验证码并获取错误信息
        std::string errorMsg;
        bool success = m_smtpManager->SendVerificationCode(m_username, m_email, &errorMsg);
        if (success) {
            MessageBox(_T("验证码已重新发送至您的邮箱！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
        }
        else {
            // 显示详细错误信息
            CString errorInfo = _T("验证码发送失败: ") + CString(errorMsg.c_str());
            // 限制错误信息长度，避免对话框过大
            if (errorInfo.GetLength() > 200) {
                errorInfo = errorInfo.Left(197) + _T("...");
            }
            MessageBox(errorInfo, _T("发送错误"), MB_OK | MB_ICONERROR);
        }
    }
    else {
        MessageBox(_T("系统错误，无法发送验证码！"), _T("错误"), MB_OK | MB_ICONERROR);
    }
}

void CVerifyEmailCodeDlg::OnBnClickedOk()
{
    // 获取用户输入的验证码
    CString codeStr;
    m_editVerificationCode.GetWindowText(codeStr);

    if (codeStr.IsEmpty()) {
        MessageBox(_T("请输入验证码！"), _T("提示"), MB_OK | MB_ICONWARNING);
        m_editVerificationCode.SetFocus();
        return;
    }

    // 验证验证码
    std::string code = CT2A(codeStr.GetString());
    if (m_smtpManager && m_smtpManager->VerifyCode(m_username, code)) {
        m_isVerified = true;
        // 停止定时器
        if (m_timerId != 0) {
            KillTimer(m_timerId);
            m_timerId = 0;
        }
        CDialogEx::OnOK();
    }
    else {
        // 检查是否过期或超过尝试次数
        if (m_smtpManager && m_smtpManager->IsCodeExpired(m_username)) {
            MessageBox(_T("验证码已过期，请重新获取！"), _T("错误"), MB_OK | MB_ICONERROR);
            // 重置状态，允许用户重新获取验证码
            EnableResendButton(true);
            m_staticCountdown.SetWindowText(_T(""));
        }
        else if (m_smtpManager && m_smtpManager->IsAttemptLimitExceeded(m_username)) {
            MessageBox(_T("验证码尝试次数过多，请稍后重试！"), _T("错误"), MB_OK | MB_ICONERROR);
            // 重置状态，允许用户重新获取验证码
            m_smtpManager->ResetUserCode(m_username);
            EnableResendButton(true);
            m_staticCountdown.SetWindowText(_T(""));
        }
        else {
            // 获取剩余时间
            int remainingTime = 0;
            if (m_smtpManager) {
                remainingTime = m_smtpManager->GetRemainingTime(m_username);
            }

            CString errorMsg;
            if (remainingTime > 0) {
                errorMsg.Format(_T("验证码错误！剩余尝试时间：%d 秒"), remainingTime);
            }
            else {
                errorMsg = _T("验证码错误！");
            }
            MessageBox(errorMsg, _T("错误"), MB_OK | MB_ICONERROR);
            m_editVerificationCode.SetFocus();
        }
    }
}

void CVerifyEmailCodeDlg::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == m_timerId) {
        m_countdownSeconds--;
        UpdateCountdownDisplay();

        if (m_countdownSeconds <= 0) {
            KillTimer(m_timerId);
            m_timerId = 0;
            EnableResendButton(true);
            m_staticCountdown.SetWindowText(_T("可以重新获取验证码"));
        }
    }

    CDialogEx::OnTimer(nIDEvent);
}

void CVerifyEmailCodeDlg::StartCountdown()
{
    // 确保之前的定时器已停止
    if (m_timerId != 0) {
        KillTimer(m_timerId);
    }

    // 开始新的定时器
    m_timerId = SetTimer(1, 1000, nullptr); // 每秒触发一次
    UpdateCountdownDisplay();
}

void CVerifyEmailCodeDlg::UpdateCountdownDisplay()
{
    CString countdownText;
    countdownText.Format(_T("%d 秒后可以重新获取"), m_countdownSeconds);
    m_staticCountdown.SetWindowText(countdownText);
}

void CVerifyEmailCodeDlg::EnableResendButton(bool enable)
{
    m_btnResendCode.EnableWindow(enable);
}

// 辅助函数
std::string CVerifyEmailCodeDlg::CStringToString(const CString& cstr)
{
    return CT2A(cstr.GetString());
}

CString CVerifyEmailCodeDlg::StringToCString(const std::string& str)
{
#ifdef _UNICODE
    // 多字节到Unicode转换 - 使用CP_ACP匹配系统默认编码（GBK）
    int len = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
    if (len <= 1) return CString();
    CString cstr;
    MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, cstr.GetBuffer(len), len);
    cstr.ReleaseBuffer();
    return cstr;
#else
    // ANSI直接转换
    return CString(str.c_str());
#endif
}