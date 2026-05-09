#pragma once
#include "SmtpManager.h"

// CVerifyEmailCodeDlg 对话框
class CVerifyEmailCodeDlg : public CDialogEx
{
    DECLARE_DYNAMIC(CVerifyEmailCodeDlg)

public:
    CVerifyEmailCodeDlg(CWnd* pParent = nullptr);   // 标准构造函数
    CVerifyEmailCodeDlg(CWnd* pParent, SmtpManager* smtpManager, const std::string& username, const std::string& email);
    virtual ~CVerifyEmailCodeDlg();

    // 对话框数据
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_VERIFY_EMAIL_CODE_DIALOG };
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
    afx_msg void OnDestroy();
    afx_msg void OnBnClickedBtnResendCode();
    afx_msg void OnBnClickedOk();

    // 成员函数
public:
    bool IsVerified() const { return m_isVerified; }

private:
    void StartCountdown();
    void UpdateCountdownDisplay();
    void EnableResendButton(bool enable);
    std::string CStringToString(const CString& cstr);
    CString StringToCString(const std::string& str);

private:
    // 成员变量
    SmtpManager* m_smtpManager;
    std::string m_username;
    std::string m_email;
    bool m_isVerified;
    int m_countdownSeconds;
    UINT_PTR m_timerId;
    HICON m_hIcon;

    // 控件变量
    CEdit m_editVerificationCode;
    CButton m_btnResendCode;
    CStatic m_staticCountdown;
    CStatic m_staticEmailHint;
};