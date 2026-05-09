#include "pch.h"
#include "Login3.h"
#include "VerifySecurityQuestionsDlg.h"
#include "afxdialogex.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// CVerifySecurityQuestionsDlg 对话框
IMPLEMENT_DYNAMIC(CVerifySecurityQuestionsDlg, CDialogEx)

CVerifySecurityQuestionsDlg::CVerifySecurityQuestionsDlg(CWnd* pParent, UserManager* pUserManager, const std::string& username)
    : CDialogEx(IDD_VERIFY_SECURITY_QUESTIONS_DLG, pParent)
    , m_pUserManager(pUserManager)
    , m_username(username)
    , m_bVerified(false)
{
}

CVerifySecurityQuestionsDlg::~CVerifySecurityQuestionsDlg()
{
}

void CVerifySecurityQuestionsDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_STATIC_QUESTION1, m_staticQuestion1);
    DDX_Control(pDX, IDC_STATIC_QUESTION2, m_staticQuestion2);
    DDX_Control(pDX, IDC_STATIC_QUESTION3, m_staticQuestion3);
    DDX_Control(pDX, IDC_EDIT_ANSWER1, m_editAnswer1);
    DDX_Control(pDX, IDC_EDIT_ANSWER2, m_editAnswer2);
    DDX_Control(pDX, IDC_EDIT_ANSWER3, m_editAnswer3);
    DDX_Control(pDX, IDOK, m_btnVerify);
    DDX_Control(pDX, IDCANCEL, m_btnCancel);
}

BEGIN_MESSAGE_MAP(CVerifySecurityQuestionsDlg, CDialogEx)
    ON_BN_CLICKED(IDOK, &CVerifySecurityQuestionsDlg::OnBnClickedBtnVerify)
    ON_BN_CLICKED(IDCANCEL, &CVerifySecurityQuestionsDlg::OnBnClickedBtnCancel)
END_MESSAGE_MAP()

// CVerifySecurityQuestionsDlg 消息处理程序
BOOL CVerifySecurityQuestionsDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    // 设置对话框标题
    CString title;
    title.Format(_T("验证密保问题 - %s"), CString(m_username.c_str()));
    SetWindowText(title);

    // 加载密保问题
    if (!LoadSecurityQuestions()) {
        MessageBox(_T("加载密保问题失败或未设置密保问题！"), _T("错误"), MB_OK | MB_ICONERROR);
        EndDialog(IDCANCEL);
        return FALSE;
    }

    return TRUE;
}

bool CVerifySecurityQuestionsDlg::LoadSecurityQuestions()
{
    if (m_pUserManager == nullptr) {
        return false;
    }

    m_securityQuestions = m_pUserManager->GetSecurityQuestions(m_username);
    if (m_securityQuestions.size() != 3) {
        return false;
    }

    // 显示问题
    m_staticQuestion1.SetWindowText(CString(m_securityQuestions[0].question.c_str()));
    m_staticQuestion2.SetWindowText(CString(m_securityQuestions[1].question.c_str()));
    m_staticQuestion3.SetWindowText(CString(m_securityQuestions[2].question.c_str()));

    return true;
}

bool CVerifySecurityQuestionsDlg::ValidateInput()
{
    CString answer1, answer2, answer3;
    m_editAnswer1.GetWindowText(answer1);
    m_editAnswer2.GetWindowText(answer2);
    m_editAnswer3.GetWindowText(answer3);

    if (answer1.IsEmpty() || answer2.IsEmpty() || answer3.IsEmpty()) {
        MessageBox(_T("请填写所有密保问题的答案！"), _T("提示"), MB_OK | MB_ICONWARNING);
        return false;
    }

    return true;
}

void CVerifySecurityQuestionsDlg::OnBnClickedBtnVerify()
{
    if (!ValidateInput()) {
        return;
    }

    // 获取答案
    CString answer1, answer2, answer3;
    m_editAnswer1.GetWindowText(answer1);
    m_editAnswer2.GetWindowText(answer2);
    m_editAnswer3.GetWindowText(answer3);

    std::string strAnswer1 = CT2A(answer1);
    std::string strAnswer2 = CT2A(answer2);
    std::string strAnswer3 = CT2A(answer3);

    std::vector<std::string> answers = { strAnswer1, strAnswer2, strAnswer3 };

    // 验证答案
    if (m_pUserManager->VerifySecurityQuestions(m_username, answers)) {
        m_bVerified = true;
        MessageBox(_T("密保问题验证成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
        CDialogEx::OnOK();
    }
    else {
        MessageBox(_T("密保问题验证失败，请检查答案！"), _T("错误"), MB_OK | MB_ICONERROR);
        // 清空答案框
        m_editAnswer1.SetWindowText(_T(""));
        m_editAnswer2.SetWindowText(_T(""));
        m_editAnswer3.SetWindowText(_T(""));
        m_editAnswer1.SetFocus();
    }
}

void CVerifySecurityQuestionsDlg::OnBnClickedBtnCancel()
{
    if (MessageBox(_T("确定要取消验证吗？"), _T("确认"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
        CDialogEx::OnCancel();
    }
}