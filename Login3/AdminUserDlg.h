#pragma once
#include "afxcmn.h"
#include "afxwin.h"
#include "User.h"
#include "DACClient.h"  // 新增：用于角色和密级管理
#include "NetworkManager.h"  // 新增

// CAdminUserDlg 对话框

class CAdminUserDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CAdminUserDlg)

public:
	// 获取选中的用户列表
	std::vector<std::string> GetSelectedUsers();
	// 批量审核用户
	bool BatchApproveUsers(const std::vector<std::string>& usernames);
	// 批量拒绝用户
	bool BatchRejectUsers(const std::vector<std::string>& usernames);
	CAdminUserDlg(CWnd* pParent = nullptr);   // 标准构造函数
	virtual ~CAdminUserDlg();

	// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ADMIN_USER_DLG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持
	virtual BOOL OnInitDialog();

	DECLARE_MESSAGE_MAP()

private:
	bool BatchDeleteUsers(const std::vector<std::string>& usernames);
	void RefreshSelectedUserDisplay(const std::string& username);

	// 控件变量
	CListCtrl m_listUsers;
	CEdit m_editUsername;
	CEdit m_editPassword;
	CEdit m_editEmail;
	CEdit m_editPhone;
	CComboBox m_comboUserType;

	// 按钮控件
	CButton m_btnAdd;
	CButton m_btnModify;
	CButton m_btnDelete;
	CButton m_btnRefresh;
	CButton m_btnApprove;  // 添加审核通过按钮
	CButton m_btnReject;   // 添加拒绝按钮
	CButton m_btnUnlock;   // 解锁用户按钮
	CButton m_btnSelectAll;      // 全选按钮
	CButton m_btnSelectNone;     // 全不选按钮
	CButton m_btnBatchApprove;   // 批量审核按钮
	CButton m_btnBatchReject;    // 批量拒绝按钮
	CButton m_btnBatchDelete;    // 批量删除按钮
	CButton m_btnBatchUnlock;    // 批量解锁按钮
	CButton m_btnSetRole;        // 新增：设置角色按钮
	CButton m_btnSetLabel;       // 新增：设置密级按钮
	CButton m_btnBatchSetRole;   // 新增：批量设置角色按钮
	CButton m_btnBatchSetLabel;  // 新增：批量设置密级按钮
	CButton m_btnPermManager;    // 新增：权限管理按钮

	// 用户管理器指针
	UserManager* m_pUserManager;

	// 新增：DAC客户端指针（用于角色和密级管理）
	DACClient* m_pDACClient;

	// 当前选中用户的索引
	int m_selectedUserIndex;

	// 🔑 新增：当前登录的管理员用户名
	std::string m_currentAdminUsername;

	// 🔑 新增：原始用户名（用于防止修改用户名）
	std::string m_originalUsername;

	// 🔑 新增：当前登录用户的角色和密级
	UserRole m_currentUserRole;
	SecurityLabel m_currentUserLabel;
	AccessMode m_accessMode;

	// 初始化用户列表
	void InitUserList();

	// 更新用户列表显示
	void UpdateUserList();

	// 清空输入框
	void ClearInputFields();

	// 验证输入
	bool ValidateInput();

	// 获取用户类型组合框当前选择
	UserType GetUserTypeFromCombo();

	// 设置用户类型组合框选择
	void SetUserTypeToCombo(UserType userType);

public:
	// 设置用户管理器
	void SetUserManager(UserManager* userManager) { m_pUserManager = userManager; }

	// 新增：设置DAC客户端
	void SetDACClient(DACClient* dacClient) { m_pDACClient = dacClient; }

	// 🔑 新增：设置当前管理员用户名和角色信息
	void SetCurrentAdmin(const std::string& adminUsername) { m_currentAdminUsername = adminUsername; }
	void SetCurrentUserRole(UserRole role, SecurityLabel label) { 
		m_currentUserRole = role; 
		m_currentUserLabel = label; 
		UpdateButtonVisibility(); 
	}

	// 🔑 根据当前用户角色和模式更新按钮可见性
	void UpdateButtonVisibility();
	void RefreshModeFromServer();

public:
	// 消息处理函数
	afx_msg void OnBnClickedBtnAdd();
	afx_msg void OnBnClickedBtnModify();
	afx_msg void OnBnClickedBtnDelete();
	afx_msg void OnBnClickedBtnRefresh();
	afx_msg void OnBnClickedBtnApprove();
	afx_msg void OnBnClickedBtnReject();
	afx_msg void OnBnClickedBtnUnlock();
	afx_msg void OnBnClickedBtnSelectAll();
	afx_msg void OnBnClickedBtnSelectNone();
	afx_msg void OnBnClickedBtnBatchApprove();
	afx_msg void OnBnClickedBtnBatchReject();
	afx_msg void OnBnClickedBtnBatchDelete();
	afx_msg void OnBnClickedBtnBatchUnlock();
	afx_msg void OnBnClickedBtnSetRole();     // 新增：设置角色
	afx_msg void OnBnClickedBtnSetLabel();   // 新增：设置密级
	afx_msg void OnBnClickedBtnBatchSetRole();  // 新增：批量设置角色
	afx_msg void OnBnClickedBtnBatchSetLabel(); // 新增：批量设置密级
	afx_msg void OnBnClickedBtnPermManager();   // 新增：打开权限管理界面
	afx_msg void OnNMClickListUsers(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnNMDblclkListUsers(NMHDR* pNMHDR, LRESULT* pResult);

public:
	// 批量解锁用户
	bool BatchUnlockUsers(const std::vector<std::string>& usernames);
};