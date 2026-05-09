#pragma once
#include "afxdialogex.h"
#include "resource.h"
#include "FileManagerClient.h"
#include "DACClient.h"

// 文件管理对话框
class FileManagerDlg : public CDialogEx
{
    DECLARE_DYNAMIC(FileManagerDlg)

public:
    FileManagerDlg(NetworkManager& networkManager, 
                   DACClient& dacClient,
                   const std::string& username,
                   CWnd* pParent = nullptr);
    virtual ~FileManagerDlg();

    enum { IDD = IDD_FILE_MANAGER };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

    DECLARE_MESSAGE_MAP()

private:
    // 成员变量
    NetworkManager& m_networkManager;
    DACClient& m_dacClient;
    FileManagerClient m_fileManager;
    std::string m_username;

    // 控件
    CListCtrl m_fileList;
    CEdit m_editContent;
    CButton m_btnCreate;
    CButton m_btnEdit;
    CButton m_btnDelete;
    CButton m_btnShare;
    CButton m_btnRefresh;
    CButton m_btnSetLabel;  // 新增：设置密级按钮

    // 当前选中的文件
    std::string m_selectedFileId;

    // 初始化文件列表
    void InitFileList();

    // 刷新文件列表
    void RefreshFileList();

    // 显示文件内容
    void ShowFileContent(const std::string& fileId);

    // 获取选中的文件ID
    std::string GetSelectedFileId();

    // 输入框工具方法
    BOOL InputBox(LPCTSTR lpszTitle, LPCTSTR lpszPrompt, CString& value);

    // 消息处理
    afx_msg void OnBnClickedBtnCreate();
    afx_msg void OnBnClickedBtnEdit();
    afx_msg void OnBnClickedBtnDelete();
    afx_msg void OnBnClickedBtnShare();
    afx_msg void OnBnClickedBtnRefresh();
    afx_msg void OnBnClickedBtnSetLabel();  // 新增：设置密级
    afx_msg void OnFileListItemChanged(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnFileListDblClick(NMHDR* pNMHDR, LRESULT* pResult);
};
