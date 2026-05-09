#include "pch.h"
#include "InputDialog.h"
#include "resource.h"

CInputDialog::CInputDialog(CWnd* pParent)
    : CDialogEx(IDD_INPUT_DIALOG, pParent)
{
}

CInputDialog::~CInputDialog()
{
}

void CInputDialog::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Text(pDX, IDC_EDIT_INPUT, m_strInput);
}

BEGIN_MESSAGE_MAP(CInputDialog, CDialogEx)
END_MESSAGE_MAP()

BOOL CInputDialog::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    SetWindowText(m_strTitle);
    SetDlgItemText(IDC_STATIC_PROMPT, m_strPrompt);

    return TRUE;
}
