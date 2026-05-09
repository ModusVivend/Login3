#include "pch.h"
#include "resource.h"  // 包含资源定义
#include "VerifyOTPDlg.h"
#include "afxdialogex.h"
#include <sstream>
#include <iomanip>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif
#include "VerifyEmailCodeDlg.h"

// CVerifyOTPDlg 对话框

IMPLEMENT_DYNAMIC(CVerifyOTPDlg, CDialogEx)

CVerifyOTPDlg::CVerifyOTPDlg(CWnd* pParent /*=nullptr*/)
    : CDialogEx(IDD_VERIFY_OTP_DIALOG, pParent)
    , m_sessionId("")
    , m_target("")
    , m_purpose("")
    , m_userInfo("")
    , m_method(OTPSendMethod::EMAIL)
    , m_isVerified(false)
    , m_countdownSeconds(CVerifyOTPDlg::OTP_EXPIRY_SECONDS)
    , m_timerId(0)
    , m_hIcon(nullptr)
    , m_verificationCallback(nullptr)
    , m_resendCooldown(0)
    , m_verificationAttempts(0)
    , m_canResend(true)
{
}

CVerifyOTPDlg::CVerifyOTPDlg(const std::string& sessionId, const std::string& target, 
                            const std::string& promptText, const std::string& purpose, CWnd* pParent)
    : CDialogEx(IDD_VERIFY_OTP_DIALOG, pParent)
    , m_sessionId(sessionId)
    , m_target(target)
    , m_promptText(promptText)
    , m_purpose(purpose)
    , m_userInfo("")
    , m_method(OTPSendMethod::EMAIL) // 默认设置为EMAIL
    , m_isVerified(false)
    , m_countdownSeconds(CVerifyOTPDlg::OTP_EXPIRY_SECONDS)
    , m_timerId(0)
    , m_hIcon(nullptr)
    , m_verificationCallback(nullptr)
    , m_resendCooldown(0)
    , m_verificationAttempts(0)
    , m_canResend(true)
{
}

CVerifyOTPDlg::~CVerifyOTPDlg()
{
    if (m_timerId) {
        KillTimer(m_timerId);
    }
}

void CVerifyOTPDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_EDIT_OTP_CODE, m_editVerificationCode);
    DDX_Control(pDX, IDC_BTN_RESEND_OTP, m_btnResendCode);
    DDX_Control(pDX, IDC_BTN_VERIFY_OK, m_btnOK);
    DDX_Control(pDX, IDC_BTN_VERIFY_CANCEL, m_btnCancel);
    DDX_Control(pDX, IDC_STATIC_COUNTDOWN, m_staticCountdown);
    DDX_Control(pDX, IDC_STATIC_TARGET_INFO, m_staticTargetInfo);
    DDX_Control(pDX, IDC_STATIC_PURPOSE, m_staticPurpose);
    DDX_Control(pDX, IDC_PROGRESS_COUNTDOWN, m_progressCountdown);
    DDX_Control(pDX, IDC_STATIC_INSTRUCTIONS, m_staticInstructions);
}

BEGIN_MESSAGE_MAP(CVerifyOTPDlg, CDialogEx)
    ON_WM_SYSCOMMAND()
    ON_WM_PAINT()
    ON_WM_QUERYDRAGICON()
    ON_WM_TIMER()
    ON_BN_CLICKED(IDC_BTN_RESEND_OTP, &CVerifyOTPDlg::OnBnClickedBtnResendCode)
    ON_BN_CLICKED(IDC_BTN_VERIFY_OK, &CVerifyOTPDlg::OnBnClickedOk)
    ON_BN_CLICKED(IDC_BTN_VERIFY_CANCEL, &CVerifyOTPDlg::OnBnClickedCancel)
    ON_EN_CHANGE(IDC_EDIT_OTP_CODE, &CVerifyOTPDlg::OnEnChangeEditOtpCode)
END_MESSAGE_MAP()

BOOL CVerifyOTPDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    // 添加系统菜单
    ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
    ASSERT(IDM_ABOUTBOX < 0xF000);

    CMenu* pSysMenu = GetSystemMenu(FALSE);
    if (pSysMenu != nullptr) {
        BOOL bNameValid;
        CString strAboutMenu;
        bNameValid = strAboutMenu.LoadString(IDS_ABOUTBOX);
        ASSERT(bNameValid);
        if (!strAboutMenu.IsEmpty()) {
            pSysMenu->AppendMenu(MF_SEPARATOR);
            pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
        }
    }

    // 设置图标
    m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
    SetIcon(m_hIcon, TRUE);         // 设置大图标
    SetIcon(m_hIcon, FALSE);        // 设置小图标

    // 初始化UI
    InitializeUI();

    // 启动倒计时
    StartCountdown();

    return TRUE;  // 返回TRUE 除非您设置焦点到控件
}

void CVerifyOTPDlg::InitializeUI()
{
    // 设置对话框标题
    CString title;
    title.Format(_T("验证%s - %s"), 
                m_method == OTPSendMethod::EMAIL ? _T("邮件") : _T("短信"), 
                StringToCString(m_purpose).GetString());
    SetWindowText(title);

    // 设置目标信息
    CString targetInfo;
    if (m_method == OTPSendMethod::EMAIL) {
        targetInfo.Format(_T("验证码已发送到邮箱: %s"), StringToCString(m_target).GetString());
    } else {
        targetInfo.Format(_T("验证码已发送到手机: %s"), StringToCString(m_target).GetString());
    }
    m_staticTargetInfo.SetWindowText(targetInfo);

    // 设置目的信息
    CString purposeInfo;
    purposeInfo.Format(_T("验证目的: %s"), StringToCString(m_purpose).GetString());
    m_staticPurpose.SetWindowText(purposeInfo);

    // 设置说明文字
    CString instructions;
    instructions.Format(_T("请输入您收到的%d位验证码，验证码%d分钟内有效。"), 6, 5);
    m_staticInstructions.SetWindowText(instructions);

    // 设置进度条
    m_progressCountdown.SetRange(0, CVerifyOTPDlg::OTP_EXPIRY_SECONDS);
    m_progressCountdown.SetPos(CVerifyOTPDlg::OTP_EXPIRY_SECONDS);

    // 更新倒计时显示
    UpdateCountdownDisplay();

    // 设置输入框限制
    m_editVerificationCode.SetLimitText(6); // 最多6位数字

    // 启用/禁用重新发送按钮
    EnableResendButton(true);
}

void CVerifyOTPDlg::StartCountdown()
{
    m_timerId = SetTimer(1, 1000, nullptr); // 每秒更新一次
}

void CVerifyOTPDlg::UpdateCountdownDisplay()
{
    int minutes = m_countdownSeconds / 60;
    int seconds = m_countdownSeconds % 60;

    CString countdown;
    countdown.Format(_T("剩余时间: %02d:%02d"), minutes, seconds);
    m_staticCountdown.SetWindowText(countdown);

    // 更新进度条
    m_progressCountdown.SetPos(m_countdownSeconds);

    // 改变颜色提醒（使用进度条颜色变化替代文本颜色）
    if (m_countdownSeconds <= 60) {
        // 剩余1分钟时进度条显示红色
        m_progressCountdown.SetBarColor(RGB(255, 0, 0)); // 红色
    } else if (m_countdownSeconds <= 120) {
        // 剩余2分钟时进度条显示橙色
        m_progressCountdown.SetBarColor(RGB(255, 165, 0)); // 橙色
    } else {
        // 正常时间进度条显示绿色
        m_progressCountdown.SetBarColor(RGB(0, 128, 0)); // 绿色
    }
}

void CVerifyOTPDlg::EnableResendButton(bool enable)
{
    m_btnResendCode.EnableWindow(enable && m_resendCooldown <= 0);
    
    if (enable && m_resendCooldown <= 0) {
        m_btnResendCode.SetWindowText(_T("重新发送"));
    } else if (m_resendCooldown > 0) {
        CString btnText;
        btnText.Format(_T("重新发送 (%d)"), m_resendCooldown);
        m_btnResendCode.SetWindowText(btnText);
    }
}

std::string CVerifyOTPDlg::FormatCountdown(int seconds)
{
    std::stringstream ss;
    ss << std::setfill('0') << std::setw(2) << (seconds / 60) 
       << ":" << std::setw(2) << (seconds % 60);
    return ss.str();
}

CString CVerifyOTPDlg::StringToCString(const std::string& str)
{
    return CString(str.c_str());
}

std::string CVerifyOTPDlg::CStringToString(const CString& cstr)
{
    return std::string(CT2A(cstr));
}

void CVerifyOTPDlg::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == m_timerId) {
        // 更新倒计时
        if (m_countdownSeconds > 0) {
            m_countdownSeconds--;
            
            // 更新重发冷却时间
            if (m_resendCooldown > 0) {
                m_resendCooldown--;
            }

            UpdateCountdownDisplay();
            EnableResendButton(true);

            // 检查OTP状态
            CheckOTPStatus();
        } else {
            // OTP已过期
            KillTimer(m_timerId);
            m_timerId = 0;
            
            m_editVerificationCode.EnableWindow(FALSE);
            m_btnOK.EnableWindow(FALSE);
            m_btnResendCode.EnableWindow(TRUE);
            
            m_staticCountdown.SetWindowText(_T("验证码已过期"));
            // 使用进度条颜色变化表示过期状态
            m_progressCountdown.SetBarColor(RGB(255, 0, 0)); // 红色表示过期

            // 提示用户重新获取验证码
            MessageBox(_T("验证码已过期，请重新获取。"), _T("验证码过期"), MB_OK | MB_ICONWARNING);
        }
    }

    CDialogEx::OnTimer(nIDEvent);
}

void CVerifyOTPDlg::CheckOTPStatus()
{
    OTPSessionManager* otpManager = OTPSessionManager::GetInstance();
    OTPStatus status = otpManager->GetOTPStatus(m_sessionId);

    switch (status) {
    case OTPStatus::VERIFIED:
        KillTimer(m_timerId);
        m_timerId = 0;
        m_isVerified = true;
        EndDialog(IDOK);
        break;

    case OTPStatus::EXPIRED:
        KillTimer(m_timerId);
        m_timerId = 0;
        m_staticCountdown.SetWindowText(_T("验证码已过期"));
        // 使用进度条颜色变化表示过期状态
        m_progressCountdown.SetBarColor(RGB(255, 0, 0)); // 红色表示过期
        m_editVerificationCode.EnableWindow(FALSE);
        m_btnOK.EnableWindow(FALSE);
        MessageBox(_T("验证码已过期。"), _T("验证失败"), MB_OK | MB_ICONERROR);
        break;

    default:
        // 继续倒计时
        break;
    }
}

void CVerifyOTPDlg::OnBnClickedBtnResendCode()
{
    if (m_resendCooldown > 0 || !m_canResend) {
        return;
    }

    if (ResendOTP()) {
        // 重置倒计时
        m_countdownSeconds = CVerifyOTPDlg::OTP_EXPIRY_SECONDS;
    m_resendCooldown = CVerifyOTPDlg::RESEND_COOLDOWN_SECONDS;
        m_verificationAttempts = 0;
        
        // 清空输入框
        m_editVerificationCode.SetWindowText(_T(""));
        m_editVerificationCode.SetFocus();

        // 更新UI
        UpdateCountdownDisplay();
        EnableResendButton(false);

        MessageBox(_T("验证码已重新发送。"), _T("发送成功"), MB_OK | MB_ICONINFORMATION);
    } else {
        MessageBox(_T("发送验证码失败，请稍后重试。"), _T("发送失败"), MB_OK | MB_ICONERROR);
    }
}

bool CVerifyOTPDlg::ResendOTP()
{
    OTPSessionManager* otpManager = OTPSessionManager::GetInstance();
    
    std::string errorMsg;
    std::string newSessionId = otpManager->GenerateAndSendOTP(
        m_userInfo, m_target, m_method, m_purpose, &errorMsg);

    if (!newSessionId.empty()) {
        m_sessionId = newSessionId;
        return true;
    }

    return false;
}

void CVerifyOTPDlg::OnBnClickedOk()
{
    if (VerifyCurrentInput()) {
        if (m_verificationCallback) {
            m_verificationCallback(true, m_sessionId);
        }
        EndDialog(IDOK);
    }
}

void CVerifyOTPDlg::OnBnClickedCancel()
{
    if (m_verificationCallback) {
        m_verificationCallback(false, m_sessionId);
    }
    EndDialog(IDCANCEL);
}

void CVerifyOTPDlg::OnEnChangeEditOtpCode()
{
    // 实时验证输入内容
    CString code;
    m_editVerificationCode.GetWindowText(code);

    // 自动验证6位数字
    if (code.GetLength() == 6) {
        // 延迟验证，让用户有时间查看输入
        SetTimer(2, 500, nullptr); // 500ms后验证
    }
}

void CVerifyOTPDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
    if ((nID & 0xFFF0) == IDM_ABOUTBOX) {
        // TODO: 在此添加消息处理程序代码
    } else {
        CDialogEx::OnSysCommand(nID, lParam);
    }
}

void CVerifyOTPDlg::OnPaint()
{
    if (IsIconic()) {
        CPaintDC dc(this); // 设备上下文用于绘制

        SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

        // 客户矩形中的中心图标
        int cxIcon = GetSystemMetrics(SM_CXICON);
        int cyIcon = GetSystemMetrics(SM_CYICON);
        CRect rect;
        GetClientRect(&rect);
        int x = (rect.Width() - cxIcon + 1) / 2;
        int y = (rect.Height() - cyIcon + 1) / 2;

        dc.DrawIcon(x, y, m_hIcon);
    } else {
        CDialogEx::OnPaint();
    }
}

HCURSOR CVerifyOTPDlg::OnQueryDragIcon()
{
    return static_cast<HCURSOR>(m_hIcon);
}

bool CVerifyOTPDlg::VerifyCurrentInput()
{
    CString code;
    m_editVerificationCode.GetWindowText(code);

    if (code.GetLength() != 6) {
        MessageBox(_T("请输入6位数字验证码。"), _T("输入错误"), MB_OK | MB_ICONWARNING);
        m_editVerificationCode.SetFocus();
        return false;
    }

    // 检查是否都是数字
    for (int i = 0; i < code.GetLength(); i++) {
        if (!isdigit(code.GetAt(i))) {
            MessageBox(_T("验证码只能包含数字。"), _T("输入错误"), MB_OK | MB_ICONWARNING);
            m_editVerificationCode.SetFocus();
            return false;
        }
    }

    // 验证OTP
    OTPSessionManager* otpManager = OTPSessionManager::GetInstance();
    std::string errorMsg;
    
    if (otpManager->VerifyOTP(m_sessionId, CStringToString(code), &errorMsg)) {
        m_isVerified = true;
        return true;
    } else {
        m_verificationAttempts++;
        
        CString errorMsgCString;
        errorMsgCString.Format(_T("验证失败: %s\n剩余尝试次数: %d"), 
                              StringToCString(errorMsg).GetString(), 
                              CVerifyOTPDlg::MAX_VERIFICATION_ATTEMPTS - m_verificationAttempts);
        
        MessageBox(errorMsgCString, _T("验证失败"), MB_OK | MB_ICONERROR);
        
        // 尝试次数过多时锁定
        if (m_verificationAttempts >= CVerifyOTPDlg::MAX_VERIFICATION_ATTEMPTS) {
            MessageBox(_T("尝试次数过多，请重新获取验证码。"), _T("验证失败"), MB_OK | MB_ICONERROR);
            m_editVerificationCode.EnableWindow(FALSE);
            m_btnOK.EnableWindow(FALSE);
            m_canResend = false;
        } else {
            // 清空输入框让用户重新输入
            m_editVerificationCode.SetWindowText(_T(""));
            m_editVerificationCode.SetFocus();
        }
        
        return false;
    }
}

void CVerifyOTPDlg::SetVerificationCallback(std::function<void(bool success, const std::string& sessionId)> callback)
{
    m_verificationCallback = callback;
}

void CVerifyOTPDlg::UpdateUIState()
{
    // 根据当前状态更新UI
    if (m_countdownSeconds <= 0) {
        // OTP已过期
        m_editVerificationCode.EnableWindow(FALSE);
        m_btnOK.EnableWindow(FALSE);
        EnableResendButton(true);
    } else if (m_verificationAttempts >= CVerifyOTPDlg::MAX_VERIFICATION_ATTEMPTS) {
        // 尝试次数过多
        m_editVerificationCode.EnableWindow(FALSE);
        m_btnOK.EnableWindow(FALSE);
        EnableResendButton(true);
    } else {
        // 正常状态
        m_editVerificationCode.EnableWindow(TRUE);
        m_btnOK.EnableWindow(TRUE);
    }
}