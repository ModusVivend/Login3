#pragma once
#include "afxdialogex.h"
#include "afxcmn.h"
#include "afxwin.h"
#include "User.h"
#include "DACClient.h"
#include "NetworkManager.h"

// 系统管理员专用对话框（只能查看用户+设置角色+权限管理）
class CSystemAdminDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CSystemAdminDlg)

public:
	CSystemAdminDlg(CWnd* pParent = nullptr);
	virtual ~CSystemAdminDlg();

	// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_SYSTEM_ADMIN_DLG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();

	DECLARE_MESSAGE_MAP()

private:
	// 控件变量
	CListCtrl m_listUsers;           // 用户列表（只读）
	CButton m_btnRefresh;            // 刷新按钮
	CButton m_btnSetRole;            // 设置角色按钮
	CButton m_btnBatchSetRole;       // 批量设置角色按钮
	CButton m_btnPermManager;        // 权限管理按钮

	// 管理器指针
	UserManager* m_pUserManager;
	DACClient* m_pDACClient;

	// 当前管理员信息
	std::string m_currentAdminUsername;
	UserRole m_currentUserRole;
	SecurityLabel m_currentUserLabel;
	AccessMode m_accessMode;

	// 选中的用户索引
	int m_selectedUserIndex;

	// 初始化用户列表
	void InitUserList();

	// 更新用户列表显示
	void UpdateUserList();
	void UpdateButtonVisibility();

	// 获取选中的用户列表
	std::vector<std::string> GetSelectedUsers();

public:
	// 设置管理器
	void SetUserManager(UserManager* userManager) { m_pUserManager = userManager; }
	void SetDACClient(DACClient* dacClient) { m_pDACClient = dacClient; }
	void SetCurrentAdmin(const std::string& adminUsername) { m_currentAdminUsername = adminUsername; }
	void SetCurrentUserRole(UserRole role, SecurityLabel label) {
		m_currentUserRole = role;
		m_currentUserLabel = label;
	}

	// 消息处理函数
	afx_msg void OnBnClickedBtnRefresh();
	afx_msg void OnBnClickedBtnSetRole();
	afx_msg void OnBnClickedBtnBatchSetRole();
	afx_msg void OnBnClickedBtnPermManager();
	afx_msg void OnNMClickListUsers(NMHDR* pNMHDR, LRESULT* pResult);
};
