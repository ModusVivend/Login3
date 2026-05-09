// Login3Dlg.h: 头文件
//

#pragma once
#include "User.h"
#include "AuditLogDlg.h"  // 添加审计日志对话框头文件
#include "DACClient.h"      // DAC权限客户端
#include <string>

// CLogin3Dlg 对话框
class CLogin3Dlg : public CDialogEx
{
	// 构造
public:
	// 控件变量
	CStatic m_staticPasswordStrength;
	CProgressCtrl m_progressPasswordStrength;

	// 密码强度相关方法
	enum PasswordStrength {
		WEAK = 0,
		MEDIUM = 1,
		STRONG = 2,
		VERY_STRONG = 3
	};

	PasswordStrength CheckPasswordStrength(const CString& password);
	void UpdatePasswordStrengthDisplay(const CString& password);
	CString GetPasswordStrengthText(PasswordStrength strength);

	// 消息处理函数
	afx_msg void OnEnChangeEditPassword();
	afx_msg void OnEnChangeEditNewPassword();
	bool ValidatePasswordComplexity(const CString& password);
	CLogin3Dlg(CWnd* pParent = nullptr);	// 标准构造函数
	virtual ~CLogin3Dlg();	// 析构函数

	// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_LOGIN3_DIALOG };
	// 调试窗口的资源ID
	#define IDD_DEBUG_DIALOG 134
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);	// DDX/DDV 支持

	// 实现
protected:
	HICON m_hIcon;

	// 生成的消息映射函数
	virtual BOOL OnInitDialog();
	afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
	afx_msg void OnPaint();
	afx_msg HCURSOR OnQueryDragIcon();
	DECLARE_MESSAGE_MAP()

public:
	// 控件变量
	CEdit m_editUsername;
	CEdit m_editPassword;
	CEdit m_editNewPassword;  // 添加新密码输入框
	CEdit m_editEmail;
	CEdit m_editPhone;  // 添加手机号输入框
	CButton m_btnRegister;
	CButton m_btnForgotPassword;
	CButton m_btnForgotByPhone;  // 添加通过手机号找回密码按钮
	CButton m_btnSwitchToEmail;  // 添加切换到邮箱找回按钮

	// 用户管理器
	UserManager m_userManager;
	
	// DAC权限客户端
	DACClient* m_dacClient;

	// 界面状态
	enum DialogState {
		LOGIN_STATE,
		REGISTER_STATE,
		FORGOT_PASSWORD_STATE,
		FORGOT_PASSWORD_BY_PHONE_STATE,  // 通过手机号找回密码状态
		RESET_PASSWORD_STATE,             // 重置密码状态
		SECURITY_QUESTIONS_STATE,         // 新增：密保问题验证状态
		NORMAL_USER_OPERATION_STATE       // 普通用户操作状态
	};

	DialogState m_currentState;

public:
	// 用于存储验证通过的用户名
	std::string m_verifiedUsername;
	// 用于存储当前登录的普通用户名
	std::string m_currentLoggedInUsername;

	// 函数声明
	void SwitchToLogin();
	void SwitchToRegister();
	void SwitchToForgotPassword();
	void SwitchToForgotPasswordByPhone();  // 切换到手机号找回密码界面函数
	void SwitchToResetPassword(const std::string& username);  // 切换到重置密码界面函数
	void SwitchToSecurityQuestions(const std::string& username);  // 新增：切换到密保问题验证
	void UpdateUI();
	void ShowNormalUserMenu(); // 显示普通用户操作菜单
	virtual void OnOK(); // 处理OK按钮点击事件（修改密码）

	// 字符串转换函数
	std::string CStringToString(const CString& cstr);
	CString StringToCString(const std::string& str);

	// 统一处理网络登录失败码，返回true表示已处理并应立即返回
	bool HandleNetworkLoginFailureCode(const std::string& code);

	// 特殊字符验证函数
	bool IsValidString(const std::string& str);
	std::string GenerateRandomString(size_t length);

	// 输入框辅助函数
	BOOL InputBox(LPCTSTR lpszTitle, LPCTSTR lpszPrompt, CString& value);

	// 消息处理函数
	afx_msg void OnBnClickedBtnRegister();
	afx_msg void OnBnClickedBtnForgotPassword();
	afx_msg void OnBnClickedBtnForgotByPhone();  // 添加手机号找回密码按钮处理函数
	afx_msg void OnBnClickedBtnSwitchToEmail();  // 添加切换到邮箱按钮处理函数
	afx_msg void OnBnClickedBtnSubmit();
	afx_msg void OnBnClickedBtnCancel();
	afx_msg void OnBnClickedBtnFileManager();  // 文件管理按钮
};
