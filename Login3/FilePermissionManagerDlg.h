#pragma once
#include "afxdialogex.h"
#include "afxcmn.h"
#include "NetworkManager.h"
#include <vector>
#include <string>

#ifndef IDC_BTN_GRANT_CAPABILITY
#define IDC_BTN_GRANT_CAPABILITY 1115
#endif

// 文件权限管理对话框
class CFilePermissionManagerDlg : public CDialogEx
{
    DECLARE_DYNAMIC(CFilePermissionManagerDlg)

public:
    CFilePermissionManagerDlg(CWnd* pParent = nullptr);
    virtual ~CFilePermissionManagerDlg();

    // 对话框数据
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_FILE_PERMISSION_MANAGER };
#endif

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

    DECLARE_MESSAGE_MAP()

private:
    // 控件变量
    CListCtrl m_listPermissions;  // 权限列表
    CEdit m_editUsername;         // 用户名输入框
    CEdit m_editFileName;         // 文件名输入框
    CEdit m_editPermission;       // 权限输入框
    CButton m_btnAdd;             // 添加按钮
    CButton m_btnDelete;          // 删除按钮
    CButton m_btnRefresh;         // 刷新按钮
    CButton m_btnGrantCapability; // Capability按钮

    // 网络管理器
    NetworkManager* m_pNetworkManager;
    std::string m_currentAdminUsername;

    // 权限数据结构
    struct PermissionEntry {
        std::string username;
        std::string fileName;
        std::string permission;
    };
    std::vector<PermissionEntry> m_permissions;

    // 初始化权限列表
    void InitPermissionList();

    // 更新权限列表显示
    void UpdatePermissionList();

    // 加载所有权限数据
    bool LoadAllPermissions();

    // 清空输入框
    void ClearInputFields();
    void OnBnClickedBtnGrantCapability();

public:
    // 设置网络管理器
    void SetNetworkManager(NetworkManager* networkManager) { 
        m_pNetworkManager = networkManager; 
    }
    void SetCurrentAdminUsername(const std::string& username) { m_currentAdminUsername = username; }

    // 消息处理函数
    afx_msg void OnBnClickedBtnAdd();
    afx_msg void OnBnClickedBtnDelete();
    afx_msg void OnBnClickedBtnRefresh();
    afx_msg void OnNMClickListPermissions(NMHDR* pNMHDR, LRESULT* pResult);
};
