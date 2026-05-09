#pragma once
#include "afxwin.h"
#include "User.h"

// CVerifySecurityQuestionsDlg 对话框
class CVerifySecurityQuestionsDlg : public CDialogEx
{
    DECLARE_DYNAMIC(CVerifySecurityQuestionsDlg)

public:
    CVerifySecurityQuestionsDlg(CWnd* pParent = nullptr, UserManager* pUserManager = nullptr, const std::string& username = "");
    virtual ~CVerifySecurityQuestionsDlg();

    // 对话框数据
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_VERIFY_SECURITY_QUESTIONS_DLG };
#endif

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

    DECLARE_MESSAGE_MAP()

private:
    // 控件变量
    CStatic m_staticQuestion1;
    CStatic m_staticQuestion2;
    CStatic m_staticQuestion3;
    CEdit m_editAnswer1;
    CEdit m_editAnswer2;
    CEdit m_editAnswer3;
    CButton m_btnVerify;
    CButton m_btnCancel;

    // 用户管理器和用户名
    UserManager* m_pUserManager;
    std::string m_username;

    // 密保问题
    std::vector<SecurityQuestion> m_securityQuestions;

    // 加载密保问题
    bool LoadSecurityQuestions();

    // 验证输入
    bool ValidateInput();

public:
    // 获取验证结果
    bool IsVerified() const { return m_bVerified; }

    // 消息处理函数
    afx_msg void OnBnClickedBtnVerify();
    afx_msg void OnBnClickedBtnCancel();

private:
    bool m_bVerified;
};