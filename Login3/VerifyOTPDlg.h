#pragma once
#include <string>
#include <functional>
#include "afxdialogex.h"
#include "OTPSessionManager.h"
// CVerifyOTPDlg 对话框
class CVerifyOTPDlg : public CDialogEx
{
    DECLARE_DYNAMIC(CVerifyOTPDlg)

public:
    CVerifyOTPDlg(CWnd* pParent = nullptr);   // 标准构造函数
    CVerifyOTPDlg(const std::string& sessionId, const std::string& target, const std::string& promptText, const std::string& purpose, CWnd* pParent = nullptr);
    virtual ~CVerifyOTPDlg();

    // 对话框数据
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_VERIFY_OTP_DIALOG };
#endif

protected:
    virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持
    virtual BOOL OnInitDialog();

    // 生成的消息映射函数
    DECLARE_MESSAGE_MAP()

public:
    afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
    afx_msg void OnPaint();
    afx_msg HCURSOR OnQueryDragIcon();
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnBnClickedBtnResendCode();
    afx_msg void OnBnClickedOk();
    afx_msg void OnBnClickedCancel();
    afx_msg void OnEnChangeEditOtpCode();

    // 成员函数
public:
    // 获取验证结果
    bool IsVerified() const { return m_isVerified; }
    std::string GetSessionId() const { return m_sessionId; }
    std::string GetEnteredOTP() const { return m_enteredOTP; }
    
    // 设置回调函数
    void SetVerificationCallback(std::function<void(bool success, const std::string& sessionId)> callback);

    // 获取提示信息
    std::string GetPromptText() const { return m_promptText; }

    // 静态常量 - 作为常量值提供外部访问
    static constexpr int OTP_EXPIRY_SECONDS = 300; // 5分钟
    static constexpr int RESEND_COOLDOWN_SECONDS = 60; // 60秒重新发送冷却
    static constexpr int MAX_VERIFICATION_ATTEMPTS = 3; // 最大验证尝试次数

private:
    void StartCountdown();
    void InitializeUI();
    void UpdateCountdownDisplay();
    void EnableResendButton(bool enable);
    std::string FormatCountdown(int seconds);
    std::string CStringToString(const CString& cstr);
    CString StringToCString(const std::string& str);

private:
    // 成员变量
    std::string m_sessionId;
    std::string m_target;
    std::string m_purpose;
    std::string m_userInfo;
    std::string m_promptText;
    std::string m_enteredOTP;
    OTPSendMethod m_method;
    bool m_isVerified;
    int m_countdownSeconds;
    UINT_PTR m_timerId;
    HICON m_hIcon;
    std::function<void(bool success, const std::string& sessionId)> m_verificationCallback;
    // 控件变量
    CEdit m_editVerificationCode;
    CButton m_btnResendCode;
    CButton m_btnOK;
    CButton m_btnCancel;
    CStatic m_staticCountdown;
    CStatic m_staticTargetInfo;
    CStatic m_staticPurpose;
    CProgressCtrl m_progressCountdown;
    CStatic m_staticInstructions;
    int m_resendCooldown;
    int m_verificationAttempts;
    bool m_canResend;

private:
    // 验证OTP码
    bool VerifyCurrentInput();
    
    // 重新发送OTP
    bool ResendOTP();
    
    // 更新UI状态
    void UpdateUIState();
    
    // 检查OTP状态
    void CheckOTPStatus();
};