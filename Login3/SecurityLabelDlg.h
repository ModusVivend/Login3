#pragma once
#include "afxdialogex.h"
#include "resource.h"
#include "DACClient.h"

// 安全标签选择对话框
class CSecurityLabelDlg : public CDialogEx
{
    DECLARE_DYNAMIC(CSecurityLabelDlg)

public:
    CSecurityLabelDlg(SecurityLabel currentLabel, CWnd* pParent = nullptr);
    virtual ~CSecurityLabelDlg();

    enum { IDD = IDD_INPUT_DIALOG };

    SecurityLabel GetSelectedLabel() const { return m_selectedLabel; }

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();

    DECLARE_MESSAGE_MAP()

private:
    SecurityLabel m_currentLabel;
    SecurityLabel m_selectedLabel;
    CComboBox m_comboLabel;
};
