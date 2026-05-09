#pragma once
#include "afxcmn.h"
#include "afxwin.h"
#include "User.h"
#include "Log.h"  // 添加日志管理头文件
#include <vector>
#include <string>

// CAuditLogDlg 对话框

class CAuditLogDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CAuditLogDlg)

public:
	CAuditLogDlg(CWnd* pParent = nullptr);   // 标准构造函数
	virtual ~CAuditLogDlg();

	// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_AUDIT_LOG_DLG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持
	virtual BOOL OnInitDialog();

	DECLARE_MESSAGE_MAP()

public:
	// 控件变量
	CStatic m_staticLoginInfo;    // 登录信息标签
	CStatic m_staticLoginDetails; // 登录详细信息
	CListCtrl m_listLogs;
	CEdit m_editStartDate;
	CEdit m_editEndDate;
	CComboBox m_comboUserType;
	CComboBox m_comboOperationType;
	CEdit m_editUsername;

	// 新增：修改密码相关控件
	CEdit m_editCurrentPassword;
	CEdit m_editNewPassword;
	CEdit m_editConfirmPassword;
	CButton m_btnChangePassword;

	// 按钮控件
	CButton m_btnFilter;
	CButton m_btnExport;
	CButton m_btnClear;
	CButton m_btnRefresh;

	// 日志管理器指针
	LogManager* m_pLogManager;
	UserManager* m_pUserManager;

	// 当前登录用户信息
	UserInfo m_currentUser;

	// 初始化日志列表
	void InitLogList();

	// 更新日志列表显示
	void UpdateLogList();

	// 清空筛选条件
	void ClearFilterFields();

	// 导出日志到文件
	void ExportLogsToFile();

	// 填充日志类型组合框
	void FillLogTypeCombo();

	// 设置日志管理器
	void SetLogManager(LogManager* logMgr) { m_pLogManager = logMgr; }

	// 设置用户管理器
	void SetUserManager(UserManager* userManager) { m_pUserManager = userManager; }

	// 设置当前用户
	void SetCurrentUser(const UserInfo& user) { m_currentUser = user; }

	// 新增：修改密码相关方法
	void InitChangePasswordSection();
	bool ValidatePasswordChange();
	void ChangePassword();

	// 消息处理函数
    afx_msg void OnBnClickedBtnFilter();
    afx_msg void OnBnClickedBtnExport();
    afx_msg void OnBnClickedBtnClear();
    afx_msg void OnBnClickedBtnRefresh();
    afx_msg void OnCbnSelchangeComboLogType();
    afx_msg void OnEnChangeEditLogUsername();

    // 辅助函数：将日期字符串转换为SQL格式
    std::string ConvertDateToSQLFormat(const CString& dateStr);

	// 新增：修改密码按钮处理函数
	afx_msg void OnBnClickedBtnChangePassword();
};