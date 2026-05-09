#pragma once
#include "afxwin.h"
#include "User.h"

// CSecurityQuestionsDlg 对话框
class CSecurityQuestionsDlg : public CDialogEx
{
    DECLARE_DYNAMIC(CSecurityQuestionsDlg)

public:
    CSecurityQuestionsDlg(CWnd* pParent = nullptr, UserManager* pUserManager = nullptr, const std::string& username = "");
    virtual ~CSecurityQuestionsDlg();

    // 对话框数据
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_SECURITY_QUESTIONS_DLG };
#endif

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

    DECLARE_MESSAGE_MAP()

private:
    // 预定义的密保问题列表
    std::vector<CString> m_predefinedQuestions;

    // 控件变量
    CComboBox m_comboQuestion1;
    CComboBox m_comboQuestion2;
    CComboBox m_comboQuestion3;
    CEdit m_editAnswer1;
    CEdit m_editAnswer2;
    CEdit m_editAnswer3;
    CButton m_btnOK;
    CButton m_btnCancel;

    // 用户管理器和用户名
    UserManager* m_pUserManager;
    std::string m_username;

    // 初始化预定义问题
    void InitPredefinedQuestions();

    // 验证输入
    bool ValidateInput();

public:
    // 消息处理函数
    afx_msg void OnBnClickedBtnOk();
    afx_msg void OnBnClickedBtnCancel();
    afx_msg void OnCbnSelchangeComboQuestion1();
    afx_msg void OnCbnSelchangeComboQuestion2();
    afx_msg void OnCbnSelchangeComboQuestion3();
};