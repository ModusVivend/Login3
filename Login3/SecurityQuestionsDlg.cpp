#include "pch.h"
#include "Login3.h"
#include "SecurityQuestionsDlg.h"
#include "afxdialogex.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// CSecurityQuestionsDlg 对话框
IMPLEMENT_DYNAMIC(CSecurityQuestionsDlg, CDialogEx)

CSecurityQuestionsDlg::CSecurityQuestionsDlg(CWnd* pParent, UserManager* pUserManager, const std::string& username)
    : CDialogEx(IDD_SECURITY_QUESTIONS_DLG, pParent)
    , m_pUserManager(pUserManager)
    , m_username(username)
{
}

CSecurityQuestionsDlg::~CSecurityQuestionsDlg()
{
}

void CSecurityQuestionsDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_COMBO_QUESTION1, m_comboQuestion1);
    DDX_Control(pDX, IDC_COMBO_QUESTION2, m_comboQuestion2);
    DDX_Control(pDX, IDC_COMBO_QUESTION3, m_comboQuestion3);
    DDX_Control(pDX, IDC_EDIT_ANSWER1, m_editAnswer1);
    DDX_Control(pDX, IDC_EDIT_ANSWER2, m_editAnswer2);
    DDX_Control(pDX, IDC_EDIT_ANSWER3, m_editAnswer3);
    DDX_Control(pDX, IDOK, m_btnOK);
    DDX_Control(pDX, IDCANCEL, m_btnCancel);
}

BEGIN_MESSAGE_MAP(CSecurityQuestionsDlg, CDialogEx)
    ON_BN_CLICKED(IDOK, &CSecurityQuestionsDlg::OnBnClickedBtnOk)
    ON_BN_CLICKED(IDCANCEL, &CSecurityQuestionsDlg::OnBnClickedBtnCancel)
    ON_CBN_SELCHANGE(IDC_COMBO_QUESTION1, &CSecurityQuestionsDlg::OnCbnSelchangeComboQuestion1)
    ON_CBN_SELCHANGE(IDC_COMBO_QUESTION2, &CSecurityQuestionsDlg::OnCbnSelchangeComboQuestion2)
    ON_CBN_SELCHANGE(IDC_COMBO_QUESTION3, &CSecurityQuestionsDlg::OnCbnSelchangeComboQuestion3)
END_MESSAGE_MAP()

// CSecurityQuestionsDlg 消息处理程序
BOOL CSecurityQuestionsDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    // 设置对话框标题
    SetWindowText(_T("设置密保问题"));

    // 初始化预定义问题
    InitPredefinedQuestions();

    // 填充组合框
    for (const auto& question : m_predefinedQuestions) {
        m_comboQuestion1.AddString(question);
        m_comboQuestion2.AddString(question);
        m_comboQuestion3.AddString(question);
    }

    // 设置默认选择
    m_comboQuestion1.SetCurSel(0);
    m_comboQuestion2.SetCurSel(1);
    m_comboQuestion3.SetCurSel(2);

    return TRUE;
}

void CSecurityQuestionsDlg::InitPredefinedQuestions()
{
    m_predefinedQuestions.clear();

    // 预定义的密保问题列表
    m_predefinedQuestions.push_back(_T("您出生的城市是？"));
    m_predefinedQuestions.push_back(_T("您第一所学校的名称是？"));
    m_predefinedQuestions.push_back(_T("您母亲的姓氏是？"));
    m_predefinedQuestions.push_back(_T("您宠物的名字是？"));
    m_predefinedQuestions.push_back(_T("您最喜欢的电影是？"));
    m_predefinedQuestions.push_back(_T("您童年时的绰号是？"));
    m_predefinedQuestions.push_back(_T("您最好的朋友名字是？"));
    m_predefinedQuestions.push_back(_T("您最喜欢的书籍是？"));
    m_predefinedQuestions.push_back(_T("您的座右铭是？"));
    m_predefinedQuestions.push_back(_T("您最难忘的旅行地点是？"));
    m_predefinedQuestions.push_back(_T("您第一个老师的名字是？"));
    m_predefinedQuestions.push_back(_T("您最喜欢的运动是？"));
}

bool CSecurityQuestionsDlg::ValidateInput()
{
    // 检查问题是否重复
    CString question1, question2, question3;
    m_comboQuestion1.GetWindowText(question1);
    m_comboQuestion2.GetWindowText(question2);
    m_comboQuestion3.GetWindowText(question3);

    if (question1 == question2 || question1 == question3 || question2 == question3) {
        MessageBox(_T("密保问题不能重复！"), _T("提示"), MB_OK | MB_ICONWARNING);
        return false;
    }

    // 检查答案是否为空
    CString answer1, answer2, answer3;
    m_editAnswer1.GetWindowText(answer1);
    m_editAnswer2.GetWindowText(answer2);
    m_editAnswer3.GetWindowText(answer3);

    if (answer1.IsEmpty() || answer2.IsEmpty() || answer3.IsEmpty()) {
        MessageBox(_T("请填写所有密保问题的答案！"), _T("提示"), MB_OK | MB_ICONWARNING);
        return false;
    }

    // 检查答案长度
    if (answer1.GetLength() < 2 || answer2.GetLength() < 2 || answer3.GetLength() < 2) {
        MessageBox(_T("密保答案至少需要2个字符！"), _T("提示"), MB_OK | MB_ICONWARNING);
        return false;
    }

    return true;
}

void CSecurityQuestionsDlg::OnBnClickedBtnOk()
{
    if (!ValidateInput()) {
        return;
    }

    if (m_pUserManager == nullptr) {
        MessageBox(_T("系统错误：用户管理器未初始化！"), _T("错误"), MB_OK | MB_ICONERROR);
        return;
    }

    // 获取问题和答案
    CString question1, question2, question3;
    CString answer1, answer2, answer3;

    m_comboQuestion1.GetWindowText(question1);
    m_comboQuestion2.GetWindowText(question2);
    m_comboQuestion3.GetWindowText(question3);
    m_editAnswer1.GetWindowText(answer1);
    m_editAnswer2.GetWindowText(answer2);
    m_editAnswer3.GetWindowText(answer3);

    // 转换为std::string
    std::string strQuestion1 = CT2A(question1);
    std::string strQuestion2 = CT2A(question2);
    std::string strQuestion3 = CT2A(question3);
    std::string strAnswer1 = CT2A(answer1);
    std::string strAnswer2 = CT2A(answer2);
    std::string strAnswer3 = CT2A(answer3);

    // 设置密保问题
    std::vector<std::pair<std::string, std::string>> questions = {
        {strQuestion1, strAnswer1},
        {strQuestion2, strAnswer2},
        {strQuestion3, strAnswer3}
    };

    if (m_pUserManager->SetSecurityQuestions(m_username, questions)) {
        MessageBox(_T("密保问题设置成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
        CDialogEx::OnOK();
    }
    else {
        MessageBox(_T("密保问题设置失败！"), _T("错误"), MB_OK | MB_ICONERROR);
    }
}

void CSecurityQuestionsDlg::OnBnClickedBtnCancel()
{
    if (MessageBox(_T("确定要取消设置密保问题吗？"), _T("确认"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
        CDialogEx::OnCancel();
    }
}

void CSecurityQuestionsDlg::OnCbnSelchangeComboQuestion1() {}
void CSecurityQuestionsDlg::OnCbnSelchangeComboQuestion2() {}
void CSecurityQuestionsDlg::OnCbnSelchangeComboQuestion3() {}