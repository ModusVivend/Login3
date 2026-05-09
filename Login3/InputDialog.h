#pragma once
#include "afxdialogex.h"
#include "resource.h"

// 简单输入对话框
class CInputDialog : public CDialogEx
{
public:
    CInputDialog(CWnd* pParent = nullptr);
    virtual ~CInputDialog();

    enum { IDD = IDD_INPUT_DIALOG };

    CString m_strTitle;
    CString m_strPrompt;
    CString m_strInput;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

    DECLARE_MESSAGE_MAP()
};
