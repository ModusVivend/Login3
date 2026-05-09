#include "pch.h"
#include "SecurityLabelDlg.h"

IMPLEMENT_DYNAMIC(CSecurityLabelDlg, CDialogEx)

CSecurityLabelDlg::CSecurityLabelDlg(SecurityLabel currentLabel, CWnd* pParent)
    : CDialogEx(IDD_INPUT_DIALOG, pParent)
    , m_currentLabel(currentLabel)
    , m_selectedLabel(currentLabel)
{
}

CSecurityLabelDlg::~CSecurityLabelDlg()
{
}

void CSecurityLabelDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    // 不再使用 DDX_Control 绑定，因为我们会动态创建 ComboBox
}

BEGIN_MESSAGE_MAP(CSecurityLabelDlg, CDialogEx)
END_MESSAGE_MAP()

BOOL CSecurityLabelDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    // 设置标题
    SetWindowText(_T("设置文件密级"));

    // 设置提示文本
    CString promptText;
    promptText.Format(_T("当前密级: %s\n\n请选择新的密级："),
                     CString(DACClient::GetSecurityLabelDescription(m_currentLabel).c_str()));
    SetDlgItemText(IDC_STATIC_PROMPT, promptText);

    // 获取编辑框位置，用于创建 ComboBox
    CWnd* pEdit = GetDlgItem(IDC_EDIT_INPUT);
    if (pEdit)
    {
        // 隐藏原编辑框
        pEdit->ShowWindow(SW_HIDE);

        // 获取编辑框位置
        CRect rect;
        pEdit->GetWindowRect(&rect);
        ScreenToClient(&rect);

        // 创建 ComboBox（替换编辑框）
        // 使用一个新的 ID 避免冲突
        UINT comboID = IDC_EDIT_INPUT + 1000;
        m_comboLabel.Create(WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                           rect, this, comboID);

        // 设置字体
        CFont* pFont = GetFont();
        if (pFont)
            m_comboLabel.SetFont(pFont);

        // 添加选项
        int idx0 = m_comboLabel.AddString(_T("公开 (Public)"));
        int idx1 = m_comboLabel.AddString(_T("内部 (Internal)"));
        int idx2 = m_comboLabel.AddString(_T("秘密 (Secret)"));
        int idx3 = m_comboLabel.AddString(_T("机密 (Confidential)"));

        // 设置选项数据
        m_comboLabel.SetItemData(idx0, static_cast<DWORD_PTR>(SecurityLabel::Public));
        m_comboLabel.SetItemData(idx1, static_cast<DWORD_PTR>(SecurityLabel::Internal));
        m_comboLabel.SetItemData(idx2, static_cast<DWORD_PTR>(SecurityLabel::Secret));
        m_comboLabel.SetItemData(idx3, static_cast<DWORD_PTR>(SecurityLabel::Confidential));

        // 设置当前选中项
        switch (m_currentLabel)
        {
        case SecurityLabel::Public: m_comboLabel.SetCurSel(idx0); break;
        case SecurityLabel::Internal: m_comboLabel.SetCurSel(idx1); break;
        case SecurityLabel::Secret: m_comboLabel.SetCurSel(idx2); break;
        case SecurityLabel::Confidential: m_comboLabel.SetCurSel(idx3); break;
        default: m_comboLabel.SetCurSel(idx1); break;
        }
    }

    return TRUE;
}

void CSecurityLabelDlg::OnOK()
{
    // 获取选中的密级
    int selIdx = m_comboLabel.GetCurSel();
    if (selIdx != CB_ERR)
    {
        m_selectedLabel = static_cast<SecurityLabel>(m_comboLabel.GetItemData(selIdx));
    }

    CDialogEx::OnOK();
}
