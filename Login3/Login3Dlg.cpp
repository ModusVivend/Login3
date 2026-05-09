#include "pch.h"
#include "framework.h"
#include "Login3.h"
#include "Login3Dlg.h"
#include "afxdialogex.h"
#include <string>
#include <time.h>
#include "AdminUserDlg.h"
#include "SystemAdminDlg.h"
#include "SecurityQuestionsDlg.h"
#include "VerifySecurityQuestionsDlg.h"
#include "VerifyEmailCodeDlg.h"
#include "VerifyOTPDlg.h"
#include "FileManagerDlg.h"  // 文件管理对话框
#include "Log.h"
#include "User.h"
#include <iostream>





class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg();

	// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ABOUTBOX };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

	// 实现
protected:
	DECLARE_MESSAGE_MAP()
};

CAboutDlg::CAboutDlg() : CDialogEx(IDD_ABOUTBOX)
{
}

void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()


// CLogin3Dlg 对话框

CLogin3Dlg::CLogin3Dlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_LOGIN3_DIALOG, pParent)
	, m_currentState(LOGIN_STATE)
	, m_dacClient(nullptr)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
	// 关联用户管理器和全局日志管理器
	m_userManager.SetLogManager(&g_logManager);
	
	// 初始化DAC客户端（延迟到OnInitDialog，因为需要NetworkManager先初始化）
	// m_dacClient将在OnInitDialog中创建
}

CLogin3Dlg::~CLogin3Dlg()
{
	// 释放DACClient
	if (m_dacClient != nullptr)
	{
		delete m_dacClient;
		m_dacClient = nullptr;
	}
}

void CLogin3Dlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_EDIT_USERNAME, m_editUsername);
	DDX_Control(pDX, IDC_EDIT_PASSWORD, m_editPassword);
	DDX_Control(pDX, IDC_EDIT_NEW_PASSWORD, m_editNewPassword);
	DDX_Control(pDX, IDC_EDIT_EMAIL, m_editEmail);
	DDX_Control(pDX, IDC_EDIT_PHONE, m_editPhone);
	DDX_Control(pDX, IDC_BTN_REGISTER, m_btnRegister);
	DDX_Control(pDX, IDC_BTN_FORGOT_PASSWORD, m_btnForgotPassword);
	DDX_Control(pDX, IDC_BTN_FORGOT_BY_PHONE, m_btnForgotByPhone);
	DDX_Control(pDX, IDC_BTN_SWITCH_TO_EMAIL, m_btnSwitchToEmail);
	DDX_Control(pDX, IDC_STATIC_PASSWORD_STRENGTH, m_staticPasswordStrength);
	DDX_Control(pDX, IDC_PROGRESS_PASSWORD_STRENGTH, m_progressPasswordStrength);
}

BEGIN_MESSAGE_MAP(CLogin3Dlg, CDialogEx)
	ON_WM_SYSCOMMAND()
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_BN_CLICKED(IDC_BTN_REGISTER, &CLogin3Dlg::OnBnClickedBtnRegister)
	ON_BN_CLICKED(IDC_BTN_FORGOT_PASSWORD, &CLogin3Dlg::OnBnClickedBtnForgotPassword)
	ON_BN_CLICKED(IDC_BTN_FORGOT_BY_PHONE, &CLogin3Dlg::OnBnClickedBtnForgotByPhone)
	ON_BN_CLICKED(IDC_BTN_SWITCH_TO_EMAIL, &CLogin3Dlg::OnBnClickedBtnSwitchToEmail)
	ON_BN_CLICKED(IDOK, &CLogin3Dlg::OnOK) // 修改为映射到OnOK函数
	ON_BN_CLICKED(IDCANCEL, &CLogin3Dlg::OnBnClickedBtnCancel)
	ON_EN_CHANGE(IDC_EDIT_PASSWORD, &CLogin3Dlg::OnEnChangeEditPassword)
	ON_EN_CHANGE(IDC_EDIT_NEW_PASSWORD, &CLogin3Dlg::OnEnChangeEditNewPassword)
	ON_BN_CLICKED(IDC_BTN_FILE_MANAGER, &CLogin3Dlg::OnBnClickedBtnFileManager)  // 文件管理
END_MESSAGE_MAP()


// CLogin3Dlg 消息处理程序

BOOL CLogin3Dlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// 将"关于..."菜单项添加到系统菜单中。

	// IDM_ABOUTBOX 必须在系统命令范围内。
	ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
	ASSERT(IDM_ABOUTBOX < 0xF000);
	
	// 初始化SMTP服务器配置 - QQ邮箱配置
	// 注意：使用QQ邮箱时，需要在QQ邮箱设置中开启SMTP服务并获取授权码
	m_userManager.SetSmtpServer(
		"smtp.163.com",        // QQ邮箱SMTP服务器地址
		25,                   // QQ邮箱STARTTLS端口(非直接SSL)
		"13905176397@163.com",     // 请替换为您的QQ邮箱
		"HYZD539dgxe7CnMQ", // 请替换为QQ邮箱授权码（非QQ密码）
		false                  // 端口587使用STARTTLS，不需要直接SSL连接
	);

	CMenu* pSysMenu = GetSystemMenu(FALSE);
	if (pSysMenu != nullptr)
	{
		BOOL bNameValid;
		CString strAboutMenu;
		bNameValid = strAboutMenu.LoadString(IDS_ABOUTBOX);
		ASSERT(bNameValid);
		if (!strAboutMenu.IsEmpty())
		{
			pSysMenu->AppendMenu(MF_SEPARATOR);
			pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
		}
	}

	// 设置此对话框的图标。  当应用程序主窗口不是对话框时，框架将自动
	//  执行此操作
	SetIcon(m_hIcon, TRUE);			// 设置大图标
	SetIcon(m_hIcon, FALSE);		// 设置小图标

	// 初始化用户类型组合框

	// 初始化界面
	SwitchToLogin();
	m_progressPasswordStrength.SetRange(0, 100);
	m_progressPasswordStrength.SetPos(0);
	
	// 初始化DAC客户端（NetworkManager已经就绪）
	m_dacClient = new DACClient(m_userManager.m_networkManager);

	return TRUE;

	return TRUE;  // 除非将焦点设置到控件，否则返回 TRUE
}

void CLogin3Dlg::OnSysCommand(UINT nID, LPARAM lParam)
{
	if ((nID & 0xFFF0) == IDM_ABOUTBOX)
	{
		CAboutDlg dlgAbout;
		dlgAbout.DoModal();
	}
	else
	{
		CDialogEx::OnSysCommand(nID, lParam);
	}
}

// 如果向对话框添加最小化按钮，则需要下面的代码
//  来绘制该图标。  对于使用文档/视图模型的 MFC 应用程序，
//  这将由框架自动完成。

void CLogin3Dlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this); // 用于绘制的设备上下文

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// 使图标在工作区矩形中居中
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// 绘制图标
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialogEx::OnPaint();
	}
}

//当用户拖动最小化窗口时系统调用此函数取得光标
//显示。
HCURSOR CLogin3Dlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}


void CLogin3Dlg::SwitchToRegister()
{
	m_currentState = REGISTER_STATE;
	UpdateUI();
}

void CLogin3Dlg::SwitchToForgotPassword()
{
	m_currentState = FORGOT_PASSWORD_STATE;
	UpdateUI();
}

void CLogin3Dlg::SwitchToForgotPasswordByPhone()
{
	m_currentState = FORGOT_PASSWORD_BY_PHONE_STATE;
	UpdateUI();
}

void CLogin3Dlg::SwitchToResetPassword(const std::string& username)
{
	m_currentState = RESET_PASSWORD_STATE;
	m_verifiedUsername = username;
	UpdateUI();
}

void CLogin3Dlg::SwitchToSecurityQuestions(const std::string& username)
{
	m_currentState = SECURITY_QUESTIONS_STATE;
	m_verifiedUsername = username;
	UpdateUI();
}

void CLogin3Dlg::UpdateUI()
{
	switch (m_currentState)
	{
	case LOGIN_STATE:
		// 显示登录界面元素
		GetDlgItem(IDC_STATIC_STRENGTH_LABEL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_PROGRESS_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PASSWORD)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_NEW_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_NEW_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PHONE)->ShowWindow(SW_HIDE);

		// 登录界面不显示密码强度
		GetDlgItem(IDC_STATIC_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_PROGRESS_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);

		GetDlgItem(IDC_BTN_REGISTER)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_BTN_FORGOT_PASSWORD)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_BTN_FORGOT_BY_PHONE)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_BTN_SWITCH_TO_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏
		if (GetDlgItem(IDC_BTN_FILE_MANAGER)) GetDlgItem(IDC_BTN_FILE_MANAGER)->ShowWindow(SW_HIDE);

		// 确保用户名输入框是可编辑的
		m_editUsername.EnableWindow(TRUE);
		m_editUsername.SetWindowText(_T("")); // 清空用户名
		m_editPassword.SetWindowText(_T("")); // 清空密码

		SetWindowText(_T("用户登录"));
		GetDlgItem(IDOK)->SetWindowText(_T("登录"));
		break;
	case REGISTER_STATE:
		// 显示注册界面元素
		GetDlgItem(IDC_STATIC_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_PASSWORD)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_PASSWORD)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_NEW_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_NEW_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_EMAIL)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_EMAIL)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_PHONE)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_PHONE)->ShowWindow(SW_SHOW);

		// 注册界面显示密码强度
		GetDlgItem(IDC_STATIC_STRENGTH_LABEL)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_PROGRESS_PASSWORD_STRENGTH)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_PASSWORD_STRENGTH)->ShowWindow(SW_SHOW);  // 添加这行
		m_progressPasswordStrength.SetRange(0, 100);
		m_progressPasswordStrength.SetPos(0);
		m_staticPasswordStrength.SetWindowText(_T("密码强度: 无"));

		GetDlgItem(IDC_BTN_REGISTER)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_BY_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_SWITCH_TO_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏

		// 确保用户名输入框是可编辑的
		m_editUsername.EnableWindow(TRUE);

		SetWindowText(_T("用户注册"));
		GetDlgItem(IDOK)->SetWindowText(_T("提交"));
		break;
	case FORGOT_PASSWORD_STATE:
		// 显示找回密码界面元素
		GetDlgItem(IDC_STATIC_STRENGTH_LABEL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_PROGRESS_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_NEW_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_NEW_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_EMAIL)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_EMAIL)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PHONE)->ShowWindow(SW_HIDE);

		GetDlgItem(IDC_BTN_REGISTER)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_BY_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_SWITCH_TO_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏

		// 确保用户名输入框是可编辑的
		m_editUsername.EnableWindow(TRUE);

		SetWindowText(_T("找回密码 - 第一步：邮箱验证"));
		GetDlgItem(IDOK)->SetWindowText(_T("下一步"));
		break;
	case FORGOT_PASSWORD_BY_PHONE_STATE:
		// 显示忘记密码界面元素（通过手机号）
		GetDlgItem(IDC_STATIC_STRENGTH_LABEL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_PROGRESS_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_NEW_PASSWORD)->ShowWindow(SW_HIDE);  // 第一步隐藏新密码
		GetDlgItem(IDC_EDIT_NEW_PASSWORD)->ShowWindow(SW_HIDE);    // 第一步隐藏新密码
		GetDlgItem(IDC_STATIC_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PHONE)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_PHONE)->ShowWindow(SW_SHOW);

		GetDlgItem(IDC_BTN_REGISTER)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_BY_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_SWITCH_TO_EMAIL)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏

		// 确保用户名输入框是可编辑的
		m_editUsername.EnableWindow(TRUE);

		SetWindowText(_T("找回密码 - 第一步：手机验证"));
		GetDlgItem(IDOK)->SetWindowText(_T("下一步"));
		break;

	case SECURITY_QUESTIONS_STATE:
		// 密保问题验证状态
		GetDlgItem(IDC_STATIC_STRENGTH_LABEL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_PROGRESS_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_USERNAME)->ShowWindow(SW_SHOW);
		m_editUsername.SetWindowText(StringToCString(m_verifiedUsername));
		m_editUsername.EnableWindow(FALSE);  // 用户名不可编辑

		GetDlgItem(IDC_STATIC_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_NEW_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_NEW_PASSWORD)->ShowWindow(SW_HIDE);

		GetDlgItem(IDC_STATIC_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PHONE)->ShowWindow(SW_HIDE);

		GetDlgItem(IDC_BTN_REGISTER)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_BY_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_SWITCH_TO_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏

		SetWindowText(_T("找回密码 - 第二步：密保问题验证"));
		GetDlgItem(IDOK)->SetWindowText(_T("验证"));

		// 显示提示信息
		MessageBox(_T("请回答以下密保问题以验证您的身份。"), _T("密保问题验证"), MB_OK | MB_ICONINFORMATION);
		break;
	case RESET_PASSWORD_STATE:
		// 显示重置密码界面
		GetDlgItem(IDC_STATIC_STRENGTH_LABEL)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_PROGRESS_PASSWORD_STRENGTH)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_PASSWORD_STRENGTH)->ShowWindow(SW_SHOW);  // 添加这行
		m_progressPasswordStrength.SetRange(0, 100);
		m_progressPasswordStrength.SetPos(0);
		m_staticPasswordStrength.SetWindowText(_T("密码强度: 无"));  // 初始化文本
		GetDlgItem(IDC_STATIC_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_USERNAME)->ShowWindow(SW_SHOW);
		m_editUsername.SetWindowText(StringToCString(m_verifiedUsername));
		m_editUsername.EnableWindow(FALSE);  // 用户名不可编辑

		GetDlgItem(IDC_STATIC_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_NEW_PASSWORD)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_NEW_PASSWORD)->ShowWindow(SW_SHOW);

		GetDlgItem(IDC_STATIC_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PHONE)->ShowWindow(SW_HIDE);

		GetDlgItem(IDC_BTN_REGISTER)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_BY_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_SWITCH_TO_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏

		SetWindowText(_T("找回密码 - 第三步：重置密码"));
		GetDlgItem(IDOK)->SetWindowText(_T("重置密码"));
		break;
		
	case NORMAL_USER_OPERATION_STATE:
		// 显示普通用户操作界面
		GetDlgItem(IDC_STATIC_STRENGTH_LABEL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_PROGRESS_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PASSWORD_STRENGTH)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_USERNAME)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_USERNAME)->ShowWindow(SW_SHOW);
		m_editUsername.SetWindowText(StringToCString(m_currentLoggedInUsername));
		m_editUsername.EnableWindow(FALSE);  // 用户名不可编辑

		GetDlgItem(IDC_STATIC_PASSWORD)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_PASSWORD)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_STATIC_NEW_PASSWORD)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_EDIT_NEW_PASSWORD)->ShowWindow(SW_SHOW);

		GetDlgItem(IDC_STATIC_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_STATIC_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_EDIT_PHONE)->ShowWindow(SW_HIDE);

		GetDlgItem(IDC_BTN_REGISTER)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_PASSWORD)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_FORGOT_BY_PHONE)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_SWITCH_TO_EMAIL)->ShowWindow(SW_HIDE);
		GetDlgItem(IDC_BTN_UNLOCK_USER)->ShowWindow(SW_HIDE);  // 确保解冻按钮被隐藏
		
		// 显示文件管理按钮
		if (GetDlgItem(IDC_BTN_FILE_MANAGER) != nullptr)
		{
			GetDlgItem(IDC_BTN_FILE_MANAGER)->ShowWindow(SW_SHOW);
		}

		SetWindowText(_T("普通用户操作"));
		GetDlgItem(IDOK)->SetWindowText(_T("修改密码"));
		GetDlgItem(IDCANCEL)->SetWindowText(_T("退出登录"));
		
		// 清空密码输入框
		m_editPassword.SetWindowText(_T(""));
		m_editNewPassword.SetWindowText(_T(""));
		break;
	}

	// 清空输入框（除了重置密码和密保验证状态）
	if (m_currentState != RESET_PASSWORD_STATE && m_currentState != SECURITY_QUESTIONS_STATE) {
		m_editUsername.SetWindowText(_T(""));
		m_editPassword.SetWindowText(_T(""));
		m_editNewPassword.SetWindowText(_T(""));
		m_editEmail.SetWindowText(_T(""));
		m_editPhone.SetWindowText(_T(""));
	}

	// 在密保验证状态清空新密码框（如果之前有内容）
	if (m_currentState == SECURITY_QUESTIONS_STATE) {
		m_editNewPassword.SetWindowText(_T(""));
	}

	// 设置焦点
	switch (m_currentState) {
	case LOGIN_STATE:
	case REGISTER_STATE:
	case FORGOT_PASSWORD_STATE:
	case FORGOT_PASSWORD_BY_PHONE_STATE:
		m_editUsername.SetFocus();
		break;
	case RESET_PASSWORD_STATE:
		m_editNewPassword.SetFocus();
		break;
	case SECURITY_QUESTIONS_STATE:
	{
		// 密保问题验证
		CVerifySecurityQuestionsDlg verifyDlg(this, &m_userManager, m_verifiedUsername);
		if (verifyDlg.DoModal() == IDOK && verifyDlg.IsVerified()) {
			// 密保问题验证通过，进入密码重置界面
			MessageBox(_T("密保问题验证成功！现在可以设置新密码。"), _T("验证通过"), MB_OK | MB_ICONINFORMATION);
			SwitchToResetPassword(m_verifiedUsername);
		}
		else {
			MessageBox(_T("密保问题验证失败！"), _T("错误"), MB_OK | MB_ICONERROR);
			// 返回登录界面，并重置用户名输入框
			m_editUsername.EnableWindow(TRUE);
			m_editUsername.SetWindowText(_T(""));
			m_editPassword.SetWindowText(_T(""));
			m_verifiedUsername.clear();
			SwitchToLogin();
		}
	}
	break;
	}
}


void CLogin3Dlg::OnBnClickedBtnRegister()
{
	SwitchToRegister();
}

void CLogin3Dlg::OnBnClickedBtnForgotPassword()
{
	// 直接切换到忘记密码界面（邮箱验证）
	SwitchToForgotPassword();

	// 显示提示信息
	MessageBox(_T("请输入用户名和邮箱进行初步验证。\n验证通过后需要进行密保问题验证。"),
		_T("找回密码 - 第一步：邮箱验证"), MB_OK | MB_ICONINFORMATION);
}

void CLogin3Dlg::OnBnClickedBtnForgotByPhone()
{
	// 切换到手机号找回界面
	SwitchToForgotPasswordByPhone();

	// 显示提示信息
	MessageBox(_T("请输入用户名和手机号进行初步验证。\n验证通过后需要进行密保问题验证。"),
		_T("找回密码 - 第一步：手机验证"), MB_OK | MB_ICONINFORMATION);
}


void CLogin3Dlg::OnBnClickedBtnSwitchToEmail()
{
	SwitchToForgotPassword();
}

// 正确的CString到std::string转换函数
std::string CLogin3Dlg::GenerateRandomString(size_t length) {
    const std::string charset = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()";
    std::string result;
    result.reserve(length);
    
    // 使用当前时间作为随机数种子
    srand(static_cast<unsigned int>(time(nullptr)));
    
    for (size_t i = 0; i < length; ++i) {
        result.push_back(charset[rand() % charset.length()]);
    }
    
    return result;
}

std::string CLogin3Dlg::CStringToString(const CString& cstr)
{
#ifdef _UNICODE
	// Unicode到多字节转换
	int len = WideCharToMultiByte(CP_UTF8, 0, cstr, -1, NULL, 0, NULL, NULL);
	if (len <= 1) return std::string();
	std::string str(len - 1, 0);
	WideCharToMultiByte(CP_UTF8, 0, cstr, -1, &str[0], len, NULL, NULL);
	return str;
#else
	// ANSI直接转换
	return std::string(cstr);
#endif
}

// 正确的std::string到CString转换函数
CString CLogin3Dlg::StringToCString(const std::string& str)
{
#ifdef _UNICODE
	// 多字节到Unicode转换 - 使用CP_ACP匹配系统默认编码（GBK）
	int len = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
	if (len <= 1) return CString();
	CString cstr;
	MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, cstr.GetBuffer(len), len);
	cstr.ReleaseBuffer();
	return cstr;
#else
	// ANSI直接转换
	return CString(str.c_str());
#endif
}

bool CLogin3Dlg::HandleNetworkLoginFailureCode(const std::string& code)
{
	if (code == "PENDING") {
		MessageBox(_T("账户待审批"), _T("登录提示"), MB_OK | MB_ICONWARNING);
		return true;
	}
	if (code == "REJECTED") {
		MessageBox(_T("账户已拒绝"), _T("登录提示"), MB_OK | MB_ICONWARNING);
		return true;
	}
	if (code == "LOCKED") {
		MessageBox(_T("账户已锁定，请联系管理员"), _T("登录提示"), MB_OK | MB_ICONWARNING);
		m_editPassword.SetWindowText(_T(""));
		m_editPassword.SetFocus();
		return true;
	}
	if (code == "MUST_CHANGE_PASSWORD") {
		m_userManager.ClearMustChangePasswordFlag();
		MessageBox(_T("密码已过期"), _T("登录提示"), MB_OK | MB_ICONWARNING);
		m_editPassword.SetWindowText(_T(""));
		m_editPassword.SetFocus();
		return true;
	}
	if (code == "INACTIVE_ACCOUNT") {
		MessageBox(_T("账户已失效"), _T("登录提示"), MB_OK | MB_ICONWARNING);
		m_editPassword.SetWindowText(_T(""));
		m_editPassword.SetFocus();
		return true;
	}
	if (code == "Wrong") {
		MessageBox(_T("用户名或密码错误"), _T("登录错误"), MB_OK | MB_ICONERROR);
		m_editPassword.SetWindowText(_T(""));
		m_editPassword.SetFocus();
		return true;
	}
	if (code == "NotFound") {
		MessageBox(_T("用户不存在"), _T("登录错误"), MB_OK | MB_ICONERROR);
		m_editPassword.SetWindowText(_T(""));
		m_editPassword.SetFocus();
		return true;
	}
	if (code == "TYPE_MISMATCH") {
		MessageBox(_T("用户类型不匹配"), _T("登录错误"), MB_OK | MB_ICONERROR);
		m_editPassword.SetWindowText(_T(""));
		m_editPassword.SetFocus();
		return true;
	}
	MessageBox(_T("网络登录失败"), _T("登录错误"), MB_OK | MB_ICONERROR);
	return true;
}

// 特殊字符验证函数
bool CLogin3Dlg::IsValidString(const std::string& str)
{
	if (str.empty()) {
		return false;
	}

	// 登录时允许所有字符，只防止明显的SQL注入字符
	for (char c : str) {
		// 防止SQL注入的基本字符限制
		if (c == '\'' || c == '\"' || c == ';' || c == '=' || c == '-' || c == '-') {
			return false;
		}

		// 允许所有可打印字符
		if (!std::isprint((unsigned char)c) && c != ' ') {
			return false;
		}
	}
	return true;
}

void CLogin3Dlg::OnOK()
{
	// 根据当前状态执行不同操作
	if (m_currentState == FORGOT_PASSWORD_STATE || m_currentState == FORGOT_PASSWORD_BY_PHONE_STATE || m_currentState == REGISTER_STATE)
	{
		// 处理忘记密码状态（邮箱验证或手机号验证）或注册状态
		OnBnClickedBtnSubmit();
	}
	else if (m_currentState == NORMAL_USER_OPERATION_STATE)
	{
		// 处理普通用户修改密码
		CString currentPassword, newPassword;
		m_editPassword.GetWindowText(currentPassword);
		m_editNewPassword.GetWindowText(newPassword);

		// 输入验证
		if (currentPassword.IsEmpty())
		{
			MessageBox(_T("请输入当前密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
			m_editPassword.SetFocus();
			return;
		}

		if (newPassword.IsEmpty())
		{
			MessageBox(_T("请输入新密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
			m_editNewPassword.SetFocus();
			return;
		}

		// 转换为std::string
		std::string strCurrentPassword = CStringToString(currentPassword);
		std::string strNewPassword = CStringToString(newPassword);

		// 验证当前密码是否正确（使用专用方法，不修改用户状态）
		if (!m_userManager.VerifyCurrentPassword(m_currentLoggedInUsername, strCurrentPassword))
		{
			MessageBox(_T("当前密码不正确！"), _T("错误"), MB_OK | MB_ICONERROR);
			m_editPassword.SetWindowText(_T(""));
			m_editPassword.SetFocus();
			return;
		}

		// 检查新密码复杂度
		if (!m_userManager.CheckPasswordComplexity(strNewPassword))
		{
			CString rules = CString(m_userManager.GetPasswordComplexityRules().c_str());
			CString errorMsg;
			errorMsg.Format(_T("新密码不符合复杂度要求！\n\n%s"), static_cast<LPCTSTR>(rules));
			MessageBox(errorMsg, _T("密码强度不足"), MB_OK | MB_ICONWARNING);
			m_editNewPassword.SetWindowText(_T(""));
			m_editNewPassword.SetFocus();
			return;
		}

		// 检查新密码是否与旧密码相同
		// 注意：这里不能简单哈希后比较，因为 Lamport 哈希链用户的密码存储方式不同
		// 这个检查由 UpdateUserPassword 方法内部处理

		// 确认修改
		if (MessageBox(_T("确认要修改密码吗？"), _T("确认修改"), MB_YESNO | MB_ICONQUESTION) != IDYES)
		{
			return;
		}

		// 🔧 关键修复：直接传入明文密码，让 UpdateUserPassword 来处理哈希
		// 不要在这里哈希，否则会导致多重哈希用户的密码被哈希两次
		if (m_userManager.UpdateUserPassword(m_currentLoggedInUsername, strNewPassword))
		{
			// 记录密码修改成功日志
			g_logManager.AddLogEntry(LogType::LOGIN, m_currentLoggedInUsername, "普通用户修改密码成功", "127.0.0.1");
			m_userManager.SaveLogToDatabase(LogType::LOGIN, m_currentLoggedInUsername, "普通用户修改密码成功", "127.0.0.1");

			MessageBox(_T("密码修改成功！请使用新密码登录。"), _T("成功"), MB_OK | MB_ICONINFORMATION);

			// 修改成功后退出登录
			m_currentLoggedInUsername.clear();
			SwitchToLogin();
		}
		else
		{
			// 记录密码修改失败日志
			g_logManager.AddLogEntry(LogType::LOGIN, m_currentLoggedInUsername, "普通用户修改密码失败", "127.0.0.1");
			m_userManager.SaveLogToDatabase(LogType::LOGIN, m_currentLoggedInUsername, "普通用户修改密码失败", "127.0.0.1");
			MessageBox(_T("密码修改失败，请重试！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
	else if (m_currentState == RESET_PASSWORD_STATE)
	{
		// 重置密码状态的处理（已有的逻辑）
		OnBnClickedBtnSubmit();
	}
	else if (m_currentState == LOGIN_STATE)
	{

		// 登录状态下，执行登录验证
		CString username, password;
		m_editUsername.GetWindowText(username);
		m_editPassword.GetWindowText(password);

		// 输入验证
		if (username.IsEmpty())
		{
			MessageBox(_T("请输入用户名！"), _T("提示"), MB_OK | MB_ICONWARNING);
			m_editUsername.SetFocus();
			return;
		}

		if (password.IsEmpty())
		{
			MessageBox(_T("请输入密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
			m_editPassword.SetFocus();
			return;
		}

		// 转换为std::string
		std::string strUsername = CStringToString(username);
		std::string strPassword = CStringToString(password);


		// 调用网络登录处理方法
		UserType actualUserType;
		bool loginSuccess;
		
		// 🔧 所有用户(包括管理员)都使用挑战值验证
		int challengeN;
		std::string challengeR;
		if (!m_userManager.ProcessNetworkGetLoginChallenges(strUsername, challengeN, challengeR)) {
			// 获取挑战值失败，用户名可能不存在，模拟密码错误
			MessageBox(_T("用户名或密码错误"), _T("登录错误"), MB_OK | MB_ICONERROR);
			return;
		}

		// 获取挑战值成功，但不要更新本地用户信息
		// N 和 R 应该完全由服务器管理，客户端只是使用，不存储

		// 🔧 关键修复：在打印调试信息前，从数据库重新加载最新数据
		// 这样调试信息中的 user.password 才是最新的
		if (m_userManager.IsDatabaseConnected()) {
			m_userManager.LoadUsersFromDatabase();
		}

		// ====== Lamport机制登录逻辑 ======
		std::string hashToSend;

		// 查找当前用户
		int userIndex = m_userManager.FindUser(strUsername);
		if (userIndex == -1)
		{
			MessageBox(_T("用户不存在"), _T("登录错误"), MB_OK | MB_ICONERROR);
			return;
		}

		const UserInfo& user = m_userManager.GetUsers()[userIndex];

		// 🔐 Lamport机制：每次登录都需要根据当前N值重新计算哈希
		// 计算 H^N(password + R)
		std::string pwdPlusR = strPassword + challengeR;
		hashToSend = m_userManager.HashNTimes(pwdPlusR, challengeN);
		
		// 调试日志
		std::string debugLog = "========== Lamport登录调试 ==========\n";
		debugLog += "N = " + std::to_string(challengeN) + "\n";
		debugLog += "R = " + challengeR + "\n";
		debugLog += "pwd + R = " + pwdPlusR + "\n";
		debugLog += "H^N(pwd+R) = " + hashToSend + "\n";
		debugLog += "user.password(DB中) = " + user.password + "\n";
		debugLog += "================================\n";
		DebugOutput(debugLog.c_str());
		// ====== Lamport机制结束 ======

		loginSuccess = m_userManager.ProcessNetworkLogin(strUsername, hashToSend, challengeR, actualUserType);
		std::string networkFailureCode = m_userManager.GetLastNetworkLoginFailureCode();
		if (!loginSuccess) {
			m_userManager.ClearLastNetworkLoginFailureCode();
			if (HandleNetworkLoginFailureCode(networkFailureCode)) {
				return;
			}
		}
		m_userManager.ClearLastNetworkLoginFailureCode();
		
		if (loginSuccess) {
			std::string userTypeStr = (actualUserType == UserType::NORMAL_USER) ? "普通用户" : 
			                         (actualUserType == UserType::SECURITY_ADMIN) ? "安全管理员" :
			                         (actualUserType == UserType::AUDIT_ADMIN) ? "审计管理员" :
			                         (actualUserType == UserType::SYSTEM_ADMIN) ? "系统管理员" : "未知类型";
		}
		if (loginSuccess)
		{
			// 登录成功且用户类型匹配
			m_verifiedUsername = strUsername;
			m_currentLoggedInUsername = strUsername;

			// 🔧 关键修复：登录成功后，从服务器重新加载最新数据
			// 这样本地的 challengeN 就会和服务器同步，修改密码时才能正确验证
			m_userManager.LoadUsersFromDatabase();

			// 🔐 检查是否需要强制修改密码（N耗尽）
			if (m_userManager.MustChangePassword()) {
				// 清除标志
				m_userManager.ClearMustChangePasswordFlag();
				
				// 提示用户
				MessageBox(_T("您的登录次数已耗尽，必须修改密码才能继续使用。\n\n请立即修改密码以重置安全哈希链。"), 
					_T("必须修改密码"), MB_OK | MB_ICONWARNING);
				
				// 只有普通用户需要强制修改密码
				if (actualUserType == UserType::NORMAL_USER) {
					// 直接切换到普通用户菜单，然后用户必须点击修改密码按钮
					ShowNormalUserMenu();
					return;
				}
				// 管理员用户继续正常流程，但在他们的对话框关闭后会返回登录界面
			}

			// 记录登录日志
			g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录成功，用户类型匹配", "127.0.0.1");
			m_userManager.SaveLogToDatabase(LogType::LOGIN, strUsername, "登录成功，用户类型匹配", "127.0.0.1");

			if (actualUserType == UserType::SECURITY_ADMIN)
			{
				// 安全管理员登录 - 完整的用户管理功能
				MessageBox(_T("安全管理员登录成功！"), _T("成功"), MB_OK | MB_ICONINFORMATION);
				
				// 创建并显示安全管理员对话框（用户管理+审核+角色密级设置+权限管理）
				CAdminUserDlg secAdminDlg;
				secAdminDlg.SetUserManager(&m_userManager);
				secAdminDlg.SetDACClient(m_dacClient);  // 设置DAC客户端
				secAdminDlg.SetCurrentAdmin(strUsername);
							
				// 获取并设置当前用户角色
				m_dacClient->SetCurrentUser(strUsername);
				UserRole currentRole;
				SecurityLabel currentLabel;
				bool isAdmin;
				if (m_dacClient->GetUserInfo(strUsername, currentRole, currentLabel, isAdmin)) {
					secAdminDlg.SetCurrentUserRole(currentRole, currentLabel);
				}
							
				secAdminDlg.DoModal();
							
				// 管理员对话框关闭后，返回登录界面
				SwitchToLogin();
			}
			else if (actualUserType == UserType::SYSTEM_ADMIN)
			{
				// 系统管理员登录 - 仅角色管理和权限管理
				MessageBox(_T("系统管理员登录成功！"), _T("成功"), MB_OK | MB_ICONINFORMATION);
				
				// 创建并显示系统管理员对话框（只能查看用户+设置角色+权限管理）
				CAdminUserDlg sysAdminDlg;
				sysAdminDlg.SetUserManager(&m_userManager);
				sysAdminDlg.SetDACClient(m_dacClient);  // 设置DAC客户端
				sysAdminDlg.SetCurrentAdmin(strUsername);
				
				// 获取并设置当前用户角色
				m_dacClient->SetCurrentUser(strUsername);
				UserRole currentRole;
				SecurityLabel currentLabel;
				bool isAdmin;
				if (m_dacClient->GetUserInfo(strUsername, currentRole, currentLabel, isAdmin)) {
					sysAdminDlg.SetCurrentUserRole(currentRole, currentLabel);
				}
				
				sysAdminDlg.DoModal();
				
				// 管理员对话框关闭后，返回登录界面
				SwitchToLogin();
			}
			else if (actualUserType == UserType::AUDIT_ADMIN)
			{
				// 审计管理员登录
				MessageBox(_T("审计管理员登录成功！"), _T("成功"), MB_OK | MB_ICONINFORMATION);
				
				// 创建并显示审计日志对话框
				CAuditLogDlg auditLogDlg;
				auditLogDlg.SetLogManager(&g_logManager);
				auditLogDlg.SetUserManager(&m_userManager);
				
				// 查找并设置当前用户信息
				int userIndex = m_userManager.FindUser(strUsername);
				if (userIndex != -1) {
					const std::vector<UserInfo>& users = m_userManager.GetUsers();
					auditLogDlg.SetCurrentUser(users[userIndex]);
				}
				
				auditLogDlg.DoModal();
				
				// 审计日志对话框关闭后，返回登录界面
				SwitchToLogin();
			}
			else
			{
				// 普通用户登录
				MessageBox(_T("登录成功！"), _T("成功"), MB_OK | MB_ICONINFORMATION);
				ShowNormalUserMenu();
			}
		}
		else
			{
					// 用户名或密码错误
					g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，用户名或密码错误", "127.0.0.1");
					
					// 🔐 检查是否是N值耗尽导致的登录失败
					if (m_userManager.MustChangePassword()) {
						// 清除标志
						m_userManager.ClearMustChangePasswordFlag();
						
						MessageBox(_T("您的登录次数已耗尽！\n\n请通过忘记密码功能重置密码，或联系管理员。"), 
							_T("登录次数耗尽"), MB_OK | MB_ICONWARNING);
						m_editPassword.SetWindowText(_T(""));
						m_editPassword.SetFocus();
						return;
					}
					
					// 检查用户是否存在
					int userIndex = m_userManager.FindUser(strUsername);
					if (userIndex != -1) {
						const std::vector<UserInfo>& users = m_userManager.GetUsers();
						const UserInfo& user = users[userIndex];
						
						// 密码错误 - 添加失败次数提示
						int remainingAttempts = 3 - user.failedLoginAttempts; // 最大失败次数为3
						g_logManager.AddLogEntry(LogType::LOGIN, strUsername,
							"登录失败，密码错误，当前失败次数=" + std::to_string(user.failedLoginAttempts), "127.0.0.1");

						CString msg;
						if (remainingAttempts > 0) {
							msg.Format(_T("密码错误！\n\n错误第%d次\n剩余尝试机会：%d次\n\n连续3次失败将导致账户被锁定3分钟。"),
								user.failedLoginAttempts, remainingAttempts);
						}
						else {
							msg.Format(_T("密码错误！\n\n错误第%d次\n\n账户已被锁定3分钟，请稍后再试。"),
								user.failedLoginAttempts);
						}
						MessageBox(msg, _T("登录错误"), MB_OK | MB_ICONERROR);
					}
					else {
						// 用户名不存在 - 为了安全考虑，模拟失败次数记录
						static std::map<std::string, int> nonexistentUserAttempts;
						nonexistentUserAttempts[strUsername]++;
						int failedAttempts = nonexistentUserAttempts[strUsername];
						int remainingAttempts = 3 - failedAttempts;

						g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，用户名不存在，当前失败次数=" + std::to_string(failedAttempts), "127.0.0.1");

						CString msg;
						if (remainingAttempts > 0) {
							msg.Format(_T("用户名不存在！\n\n错误第%d次\n剩余尝试机会：%d次\n\n连续3次失败将导致账户被锁定3分钟。"),
								failedAttempts, remainingAttempts);
						}
						else {
							msg.Format(_T("用户名不存在！\n\n错误第%d次\n\n账户已被锁定3分钟，请稍后再试。"),
								failedAttempts);
						}
						MessageBox(msg, _T("登录错误"), MB_OK | MB_ICONERROR);
					}
				m_editPassword.SetWindowText(_T(""));
				m_editPassword.SetFocus();
				}
	}

	else
	{
		// 其他未知状态使用默认行为
		// CDialogEx::OnOK(); // 注释掉以防止窗口关闭
	}

}

void CLogin3Dlg::OnBnClickedBtnCancel()
{
	if (m_currentState == LOGIN_STATE)
	{
		// 在登录界面点击取消则退出程序
		OnCancel();
	}
	else if (m_currentState == NORMAL_USER_OPERATION_STATE)
	{
		// 在普通用户操作界面点击"退出登录"按钮
		// 记录登出日志 (使用LOGIN类型替代，因为LogType中没有定义LOGOUT)
		g_logManager.AddLogEntry(LogType::LOGIN, m_currentLoggedInUsername, "普通用户退出登录", "127.0.0.1");
		m_userManager.SaveLogToDatabase(LogType::LOGIN, m_currentLoggedInUsername, "普通用户退出登录", "127.0.0.1");
		
		// 清空登录状态和用户名
		m_currentLoggedInUsername.clear();
		
		// 返回登录界面
		m_editUsername.EnableWindow(TRUE);
		m_editUsername.SetWindowText(_T(""));
		m_editPassword.SetWindowText(_T(""));
		m_editNewPassword.SetWindowText(_T(""));
		m_verifiedUsername.clear();
		SwitchToLogin();
	}
	else if (m_currentState == RESET_PASSWORD_STATE)
	{
		// 重置密码界面点击取消，返回之前的忘记密码状态
		if (!m_verifiedUsername.empty())
		{
			// 根据之前的状态决定返回邮箱还是手机号找回密码界面
			// 这里简单返回邮箱找回密码界面，实际应用中可能需要记录上一个状态
			SwitchToForgotPassword();
		}
		else
		{
			SwitchToLogin();
		}
	}
	else if (m_currentState == SECURITY_QUESTIONS_STATE)
	{
		// 密保问题验证界面点击取消，返回忘记密码界面
		if (!m_verifiedUsername.empty())
		{
			SwitchToForgotPassword();
		}
		else
		{
			SwitchToLogin();
		}
	}
	else if (m_currentState == FORGOT_PASSWORD_STATE || m_currentState == FORGOT_PASSWORD_BY_PHONE_STATE)
	{
		// 忘记密码界面点击取消，返回登录界面
		m_editUsername.EnableWindow(TRUE);
		m_editUsername.SetWindowText(_T(""));
		m_editPassword.SetWindowText(_T(""));
		m_verifiedUsername.clear();
		SwitchToLogin();
	}
	else if (m_currentState == REGISTER_STATE)
	{
		// 注册界面点击取消，返回登录界面
		m_editUsername.EnableWindow(TRUE);
		m_editUsername.SetWindowText(_T(""));
		m_editPassword.SetWindowText(_T(""));
		SwitchToLogin();
	}
}


void CLogin3Dlg::OnBnClickedBtnSubmit()
{
	CString username, password, email, phone;
	m_editUsername.GetWindowText(username);
	m_editPassword.GetWindowText(password);
	m_editEmail.GetWindowText(email);
	m_editPhone.GetWindowText(phone);

	// 使用正确的转换方法
	std::string strUsername = CStringToString(username);
	std::string strPassword = CStringToString(password);
	std::string strEmail = CStringToString(email);
	std::string strPhone = CStringToString(phone);

	switch (m_currentState)
	{
	case LOGIN_STATE:
	{
		// 登录逻辑
		if (username.IsEmpty() || password.IsEmpty())
		{
			MessageBox(_T("请输入用户名和密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
			return;
		}

		// 验证用户名和密码是否包含特殊字符
		if (!IsValidString(strUsername))
		{
			MessageBox(_T("用户名只能包含字母、数字和下划线！"), _T("提示"), MB_OK | MB_ICONWARNING);
			return;
		}

		if (!IsValidString(strPassword))
		{
			MessageBox(_T("密码只能包含字母、数字和下划线！"), _T("提示"), MB_OK | MB_ICONWARNING);
			return;
		}


		// 首先获取登录挑战值
		int challengeN = 0;
		std::string challengeR;
		bool gotChallenges = m_userManager.ProcessNetworkGetLoginChallenges(strUsername, challengeN, challengeR);
		
		if (!gotChallenges) {
			// 获取挑战值失败，可能是用户不存在或网络问题
			MessageBox(_T("获取登录信息失败"), _T("登录错误"), MB_OK | MB_ICONERROR);
			return;
		}

		// 关键修复：更新本地用户信息中的R值（因为服务器可能刷新了R）
		m_userManager.UpdateUserInfo(strUsername, [&](UserInfo& u) {
			u.challengeR = challengeR;
			u.challengeN = challengeN;
		});

		// ====== Lamport机制登录逻辑 ======
		std::string hashToSend;

		// 查找当前用户
		int userIndex = m_userManager.FindUser(strUsername);
		if (userIndex == -1)
		{
			MessageBox(_T("用户不存在！"), _T("登录失败"), MB_OK | MB_ICONERROR);
			return;
		}

		const UserInfo& user = m_userManager.GetUsers()[userIndex];

		// 🔐 Lamport机制：每次登录都需要根据当前N值重新计算哈希
		// 计算 H^N(password + R)
		std::string pwdPlusR = strPassword + challengeR;
		hashToSend = m_userManager.HashNTimes(pwdPlusR, challengeN);
		
		// 调试日志
		std::string debugLog = "========== Lamport登录调试 ==========\n";
		debugLog += "N = " + std::to_string(challengeN) + "\n";
		debugLog += "R = " + challengeR + "\n";
		debugLog += "pwd + R = " + pwdPlusR + "\n";
		debugLog += "H^N(pwd+R) = " + hashToSend + "\n";
		debugLog += "user.password(DB中) = " + user.password + "\n";
		debugLog += "================================\n";
		DebugOutput(debugLog.c_str());
		// ====== Lamport机制结束 ======

		// 调用网络登录处理方法
		UserType actualUserType;
		bool loginSuccess = m_userManager.ProcessNetworkLogin(strUsername, hashToSend, challengeR, actualUserType);
		
		if (!loginSuccess) {
			std::string networkFailCode = m_userManager.GetLastNetworkLoginFailureCode();
			m_userManager.ClearLastNetworkLoginFailureCode();
			if (HandleNetworkLoginFailureCode(networkFailCode)) {
				return;
			}
		}

		// 检查是否因为账户被锁定
		if (m_userManager.IsUserLocked(strUsername)) {
			// 获取用户详细信息以显示精确的锁定时间
			int userIndex = m_userManager.FindUser(strUsername);
			if (userIndex != -1) {
				const std::vector<UserInfo>& users = m_userManager.GetUsers();
				const UserInfo& user = users[userIndex];

				// 计算剩余锁定时间
				time_t now = time(nullptr);
				struct tm lockout_tm = {};
				sscanf(user.lockoutEndTime.c_str(), "%d-%d-%d %d:%d:%d",
					&lockout_tm.tm_year, &lockout_tm.tm_mon, &lockout_tm.tm_mday,
					&lockout_tm.tm_hour, &lockout_tm.tm_min, &lockout_tm.tm_sec);
				lockout_tm.tm_year -= 1900;
				lockout_tm.tm_mon -= 1;
				time_t lockout_end = mktime(&lockout_tm);
				int remainingTime = static_cast<int>(lockout_end - now);
				if (remainingTime < 0) remainingTime = 0;

				// 转换为分钟和秒的格式
				int minutes = remainingTime / 60;
				int seconds = remainingTime % 60;

				g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，账户已被锁定", "127.0.0.1");
				CString msg;
				msg.Format(_T("账户已被锁定！\n\n失败次数过多导致账户被锁定。\n\n剩余锁定时间：%d分钟%d秒 (总计%d秒)。\n\n请稍后再试。"), minutes, seconds, remainingTime);
				MessageBox(msg, _T("账户锁定"), MB_OK | MB_ICONWARNING);
			}
			return; // 直接返回，避免继续后续操作
		}

		if (loginSuccess)
		{
				// 登录成功且用户类型匹配
				g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录成功，用户类型匹配", "127.0.0.1");
				
				// 🔧 登录时OTP验证
				if (m_userManager.IsUserOTPRequired(strUsername)) 
				{
					bool otpVerified = false;
					bool emailOTPVerified = false;
					bool phoneOTPVerified = false;

					// 获取用户信息
					int userIndex = m_userManager.FindUser(strUsername);
					if (userIndex != -1) {
						const std::vector<UserInfo>& users = m_userManager.GetUsers();
						const UserInfo& user = users[userIndex];

						// 如果用户设置了邮箱OTP，发送邮箱OTP
						if (!user.email.empty()) {
							std::string errorMsg;
							std::string sessionId = m_userManager.SendOTPForLogin(strUsername, OTPSendMethod::EMAIL, errorMsg);
							if (!sessionId.empty()) {
								CVerifyOTPDlg verifyDlg(sessionId, user.email, "请输入发送到您邮箱的验证码", "用户登录", this);
								
								if (verifyDlg.DoModal() == IDOK) {
									// 验证邮箱OTP
									std::string otpCode = verifyDlg.GetEnteredOTP();
									std::string verifyErrorMsg;
									if (m_userManager.VerifyOTPForLogin(sessionId, otpCode, verifyErrorMsg)) {
										emailOTPVerified = true;
										g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "邮箱OTP验证成功", "127.0.0.1");
									}
									else {
										g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "邮箱OTP验证失败", "127.0.0.1");
										MessageBox(_T("邮箱OTP验证失败！"), _T("错误"), MB_OK | MB_ICONERROR);
									}
								}
							}
						}

						// 如果用户设置了手机号OTP且邮箱OTP已验证或未设置，则发送手机号OTP
						if (!user.phone.empty() && (!m_userManager.IsEmailOTPRequired(strUsername) || emailOTPVerified || user.email.empty())) {
							std::string errorMsg;
							std::string sessionId = m_userManager.SendOTPForLogin(strUsername, OTPSendMethod::SMS, errorMsg);
							if (!sessionId.empty()) {
								CVerifyOTPDlg verifyDlg(sessionId, user.phone, "请输入发送到您手机的验证码", "用户登录", this);
								
								if (verifyDlg.DoModal() == IDOK) {
									// 验证手机号OTP
									std::string otpCode = verifyDlg.GetEnteredOTP();
									std::string verifyErrorMsg;
									if (m_userManager.VerifyOTPForLogin(sessionId, otpCode, verifyErrorMsg)) {
										phoneOTPVerified = true;
										g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "手机号OTP验证成功", "127.0.0.1");
									}
									else {
										g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "手机号OTP验证失败", "127.0.0.1");
										MessageBox(_T("手机号OTP验证失败！"), _T("错误"), MB_OK | MB_ICONERROR);
									}
								}
							}
						}

						// 更新OTP验证状态
						m_userManager.UpdateUserInfo(strUsername, [&](UserInfo& userInfo) {
							if (emailOTPVerified && !user.email.empty()) {
								userInfo.emailOTPVerified = true;
							}
							if (phoneOTPVerified && !user.phone.empty()) {
								userInfo.phoneOTPVerified = true;
							}
						});
					}

					// 检查OTP验证结果
					if (m_userManager.IsEmailOTPRequired(strUsername) && !emailOTPVerified) {
						g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，邮箱OTP验证未通过", "127.0.0.1");
						return;
					}
					if (m_userManager.IsPhoneOTPRequired(strUsername) && !phoneOTPVerified) {
						g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，手机号OTP验证未通过", "127.0.0.1");
						return;
					}
				}

				// OTP验证通过，继续原有流程
				m_currentLoggedInUsername = strUsername;
				m_dacClient->SetCurrentUser(m_currentLoggedInUsername);
				if (actualUserType == UserType::SECURITY_ADMIN)
				{
					// 如果是安全管理员，打开安全管理员管理窗口
					CAdminUserDlg adminDlg(this);
					adminDlg.SetUserManager(&m_userManager);
					adminDlg.SetDACClient(m_dacClient);  // 新增：设置DAC客户端
					adminDlg.SetCurrentAdmin(strUsername);

					// 新增：获取并设置当前用户角色
					UserRole currentRole;
					SecurityLabel currentLabel;
					bool isAdmin;
					if (m_dacClient->GetUserInfo(strUsername, currentRole, currentLabel, isAdmin)) {
						adminDlg.SetCurrentUserRole(currentRole, currentLabel);
					}

					adminDlg.DoModal();
				}
				else if (actualUserType == UserType::SYSTEM_ADMIN)
				{
					// 如果是系统管理员，打开系统管理员窗口
					CSystemAdminDlg sysAdminDlg(this);
					sysAdminDlg.SetUserManager(&m_userManager);
					sysAdminDlg.SetDACClient(m_dacClient);  // 新增：设置DAC客户端
					sysAdminDlg.SetCurrentAdmin(strUsername);

					// 新增：获取并设置当前用户角色
					UserRole currentRole;
					SecurityLabel currentLabel;
					bool isAdmin;
					if (m_dacClient->GetUserInfo(strUsername, currentRole, currentLabel, isAdmin)) {
						sysAdminDlg.SetCurrentUserRole(currentRole, currentLabel);
					}

					sysAdminDlg.DoModal();
				}
				else if (actualUserType == UserType::AUDIT_ADMIN)
				{
					// 如果是审计管理员，打开审计日志窗口
					CAuditLogDlg auditLogDlg(this);
					auditLogDlg.SetLogManager(&g_logManager);
					auditLogDlg.SetUserManager(&m_userManager);

					// 查找并设置当前用户信息
					int userIndex = m_userManager.FindUser(strUsername);
					if (userIndex != -1) {
						const std::vector<UserInfo>& users = m_userManager.GetUsers();
						auditLogDlg.SetCurrentUser(users[userIndex]);
					}

					auditLogDlg.DoModal();
				}
				else
				{
					// 其他用户类型显示普通登录成功消息
					CString msg;
					CString userTypeStr;

					// 直接根据用户类型设置 Unicode 字符串，避免转换问题
					switch (actualUserType) {
					case UserType::NORMAL_USER:
						userTypeStr = _T("普通用户");
						break;
					case UserType::SECURITY_ADMIN:
						userTypeStr = _T("安全管理员");
						break;
					case UserType::AUDIT_ADMIN:
						userTypeStr = _T("审计管理员");
						break;
					case UserType::SYSTEM_ADMIN:
						userTypeStr = _T("系统管理员");
						break;
					default:
						userTypeStr = _T("未知类型");
						break;
					}

					msg.Format(_T("登录成功！用户类型：%s"), static_cast<LPCTSTR>(userTypeStr));
					MessageBox(msg, _T("提示"), MB_OK | MB_ICONINFORMATION);

					// 保存当前登录的普通用户名
					m_currentLoggedInUsername = strUsername;

					// 普通用户登录成功后，提供修改密码功能
					if (actualUserType == UserType::NORMAL_USER) {
						// 记录登录成功日志
						g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "普通用户登录成功", "127.0.0.1");
						m_userManager.SaveLogToDatabase(LogType::LOGIN, strUsername, "普通用户登录成功", "127.0.0.1");

						// 显示普通用户操作菜单
						ShowNormalUserMenu();
					}
					// 这里可以打开主程序窗口或执行其他操作
				}
		}
		else
		{
			// 检查用户审核状态
			int userIndex = m_userManager.FindUser(strUsername);
			if (userIndex != -1) {
				const std::vector<UserInfo>& users = m_userManager.GetUsers();
				const UserInfo& user = users[userIndex];

				// 检查用户审核状态
				if (user.approvalStatus != UserApprovalStatus::APPROVED) {
					if (user.approvalStatus == UserApprovalStatus::PENDING)
					{
						g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，账户待管理员审批", "127.0.0.1");
						MessageBox(_T("账户待审批"), _T("登录提示"), MB_OK | MB_ICONWARNING);
					}
					else if (user.approvalStatus == UserApprovalStatus::REJECTED)
					{
						g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，账户注册申请已被拒绝", "127.0.0.1");
						MessageBox(_T("账户已拒绝"), _T("登录提示"), MB_OK | MB_ICONWARNING);
					}
					else
					{
						g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，账户未审核通过", "127.0.0.1");
						MessageBox(_T("您的账户未审核通过，无法登录！"), _T("登录提示"), MB_OK | MB_ICONWARNING);
					}
					return;
				}

				// 普通密码错误 - 添加失败次数提示
				int remainingAttempts = 3 - user.failedLoginAttempts; // 最大失败次数为3
				g_logManager.AddLogEntry(LogType::LOGIN, strUsername,
					"登录失败，密码错误，当前失败次数=" + std::to_string(user.failedLoginAttempts), "127.0.0.1");

				CString msg;
				if (remainingAttempts > 0) {
					msg.Format(_T("密码错误！\n\n错误第%d次\n剩余尝试机会：%d次\n\n连续3次失败将导致账户被锁定3分钟。"),
						user.failedLoginAttempts, remainingAttempts);
				}
				else {
					msg.Format(_T("密码错误！\n\n错误第%d次\n\n账户已被锁定3分钟，请稍后再试。"),
						user.failedLoginAttempts);
				}
				MessageBox(msg, _T("登录错误"), MB_OK | MB_ICONERROR);
			}
			else
			{
				// 用户名不存在 - 为了安全考虑，模拟失败次数记录
				// 检查是否有针对这个不存在用户名的失败记录
				static std::map<std::string, int> nonexistentUserAttempts;
				nonexistentUserAttempts[strUsername]++;
				int failedAttempts = nonexistentUserAttempts[strUsername];
				int remainingAttempts = 3 - failedAttempts;

				g_logManager.AddLogEntry(LogType::LOGIN, strUsername, "登录失败，用户名不存在，当前失败次数=" + std::to_string(failedAttempts), "127.0.0.1");

				CString msg;
				if (remainingAttempts > 0) {
					msg.Format(_T("用户名不存在！\n\n错误第%d次\n剩余尝试机会：%d次\n\n连续3次失败将导致账户被锁定3分钟。"),
						failedAttempts, remainingAttempts);
				}
				else {
					// 模拟锁定 - 实际不会锁定不存在的用户，但给出相同的提示
					msg.Format(_T("用户名不存在！\n\n错误第%d次\n\n账户已被锁定3分钟，请稍后再试。"),
						failedAttempts);
				}
				MessageBox(msg, _T("登录错误"), MB_OK | MB_ICONERROR);
			}
		}
		break;
	}

case REGISTER_STATE:
{
	if (username.IsEmpty() || password.IsEmpty() || email.IsEmpty())
	{
		MessageBox(_T("请填写必填字段（用户名、密码、邮箱）！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	std::string strUsername = CStringToString(username);
	std::string strPassword = CStringToString(password);
	std::string strEmail = CStringToString(email);
	std::string strPhone = CStringToString(phone);

	// 发送注册检查请求，格式：REGISTER_CHECK|username|email|phone
	std::string checkRequest = std::string("REGISTER_CHECK|") + strUsername + "|" + strEmail;
	if (!strPhone.empty()) {
		checkRequest += "|" + strPhone;
	}
	checkRequest += "\n";
	std::string response = m_userManager.m_networkManager.SendRequestWithRetry(checkRequest, 3);

	// 判断服务器是否返回挑战值
	if (response.find("REGISTER_CHALLENGE|") != 0)  // 修复 starts_with
	{
		CString err = _T("注册被服务器拒绝：");
		if (response.find("Username exists") != std::string::npos) err += _T("用户名已存在");
		else if (response.find("Email exists") != std::string::npos) err += _T("邮箱已存在");
		else if (response.find("Phone exists") != std::string::npos) err += _T("手机号已存在");
		else err += CA2T(response.c_str(), CP_UTF8);
		MessageBox(err, _T("注册失败"), MB_OK | MB_ICONERROR);
		return;
	}

	// 解析 N 和 R
	size_t pos1 = response.find('|');
	size_t pos2 = response.find('|', pos1 + 1);
	if (pos1 == std::string::npos || pos2 == std::string::npos)
	{
		MessageBox(_T("服务器返回数据格式错误！"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	try {
		// 添加调试日志
		std::string nStr = response.substr(pos1 + 1, pos2 - pos1 - 1);
		std::string debugInfo = "========== 注册挑战值解析 ==========\n";
		debugInfo += "原始响应: " + response + "\n";
		debugInfo += "N字符串: [" + nStr + "]\n";
		debugInfo += "N字符串长度: " + std::to_string(nStr.length()) + "\n";
		DebugOutput(debugInfo.c_str());
		
		// 验证N字符串是否为有效数字
		if (nStr.empty() || nStr.find_first_not_of("0123456789-") != std::string::npos) {
			CString errorMsg;
			errorMsg.Format(_T("服务器返回的N值格式无效: [%s]"), CString(nStr.c_str()));
			MessageBox(errorMsg, _T("错误"), MB_OK | MB_ICONERROR);
			return;
		}
		
		int challengeN = std::stoi(nStr);
		std::string challengeR = response.substr(pos2 + 1);
		size_t newlinePos = challengeR.find('\n');
		if (newlinePos != std::string::npos) challengeR.erase(newlinePos);

		// 验证挑战值的有效性
		if (challengeN < 1000 || challengeN > 9999 || challengeR.length() < 16) {
			MessageBox(_T("服务器返回的挑战值无效！"), _T("错误"), MB_OK | MB_ICONERROR);
			return;
		}

		// 计算 H^1000(pwd + r)
		std::string pwdPlusR = strPassword + challengeR;
		std::string clientHash1000Times = m_userManager.HashNTimes(pwdPlusR, challengeN);

		// 发送最终注册
		bool registerSuccess = m_userManager.ProcessNetworkRegisterFinal(strUsername, clientHash1000Times);
		if (registerSuccess)
		{
			g_logManager.AddLogEntry(LogType::REGISTER, strUsername, "网络注册成功", "127.0.0.1");
			MessageBox(_T("恭喜！注册成功！"), _T("注册成功"), MB_OK | MB_ICONINFORMATION);

			// 🔧 关键修复：注册成功后，从服务器重新加载最新数据
			// 这样就能获取服务器刚写入的正确的 N=1000
			m_userManager.LoadUsersFromDatabase();

			// 保存下次登录要用的哈希（只在内存中更新，不持久化）
			int userIndex = m_userManager.FindUser(strUsername);
			if (userIndex != -1) {
				auto& users = const_cast<std::vector<UserInfo>&>(m_userManager.GetUsers());
				users[userIndex].nextHashToSend = clientHash1000Times;
				// 注意：不要设置 challengeN 和 challengeR，不要保存到数据库
			}

			// 设置密保
			CSecurityQuestionsDlg securityDlg(this, &m_userManager, strUsername);
			if (securityDlg.DoModal() == IDOK)
			{
				MessageBox(_T("密保设置成功！现在可以登录了！"), _T("完成"), MB_OK | MB_ICONINFORMATION);
				SwitchToLogin();
			}
			else
			{
				m_userManager.DeleteUser(strUsername);
				MessageBox(_T("必须设置密保问题，注册已取消。"), _T("提示"), MB_OK | MB_ICONWARNING);
			}
		}
		else
		{
			MessageBox(_T("注册最终失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
	catch (const std::invalid_argument& e) {
		CString errorMsg;
		errorMsg.Format(_T("注册处理异常：无效的数值转换\n\n错误信息: %s\n\n请检查网络连接或联系管理员。"), CString(e.what()));
		MessageBox(errorMsg, _T("注册错误"), MB_OK | MB_ICONERROR);
		g_logManager.AddLogEntry(LogType::REGISTER, strUsername, 
			std::string("注册处理异常(invalid_argument): ") + e.what(), "127.0.0.1");
	}
	catch (const std::out_of_range& e) {
		CString errorMsg;
		errorMsg.Format(_T("注册处理异常：数值超出范围\n\n错误信息: %s\n\n请检查网络连接或联系管理员。"), CString(e.what()));
		MessageBox(errorMsg, _T("注册错误"), MB_OK | MB_ICONERROR);
		g_logManager.AddLogEntry(LogType::REGISTER, strUsername, 
			std::string("注册处理异常(out_of_range): ") + e.what(), "127.0.0.1");
	}
	catch (const std::exception& e) {
		CString errorMsg;
		errorMsg.Format(_T("注册处理异常\n\n错误信息: %s\n\n请检查网络连接或联系管理员。"), CString(e.what()));
		MessageBox(errorMsg, _T("注册错误"), MB_OK | MB_ICONERROR);
		g_logManager.AddLogEntry(LogType::REGISTER, strUsername, 
			std::string("注册处理异常: ") + e.what(), "127.0.0.1");
	}
	break;
}

	case FORGOT_PASSWORD_STATE:
	{
		if (username.IsEmpty() || email.IsEmpty())
		{
			MessageBox(_T("请输入用户名和邮箱！"), _T("提示"), MB_OK | MB_ICONWARNING);
			return;
		}

		std::string strUsername = CStringToString(username);
		std::string strEmail = CStringToString(email);

		// 🔒 检查用户是否被锁定
		if (m_userManager.IsUserLocked(strUsername)) {
			int userIndex = m_userManager.FindUser(strUsername);
			if (userIndex != -1) {
				const std::vector<UserInfo>& users = m_userManager.GetUsers();
				const UserInfo& user = users[userIndex];

				// 计算剩余锁定时间
				time_t now = time(nullptr);
				struct tm lockout_tm = {};
				// 使用sscanf替代strptime
				sscanf(user.lockoutEndTime.c_str(), "%d-%d-%d %d:%d:%d",
					&lockout_tm.tm_year, &lockout_tm.tm_mon, &lockout_tm.tm_mday,
					&lockout_tm.tm_hour, &lockout_tm.tm_min, &lockout_tm.tm_sec);
				// 调整时间值
				lockout_tm.tm_year -= 1900; // 年份从1900开始
				lockout_tm.tm_mon -= 1;     // 月份从0开始
				time_t lockout_end = mktime(&lockout_tm);
				int remainingTime = static_cast<int>(lockout_end - now);

				CString lockMsg;
				lockMsg.Format(_T("您的账户已被锁定，无法使用忘记密码功能！\n请等待 %d 秒后再试。"), remainingTime);
				MessageBox(lockMsg, _T("账户锁定"), MB_OK | MB_ICONWARNING);
				return;
			}
			else {
				g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，账户已锁定", "127.0.0.1");
				MessageBox(_T("您的账户已被锁定，无法使用忘记密码功能！"), _T("账户锁定"), MB_OK | MB_ICONWARNING);
				return;
			}
		}

		// 第一步：验证邮箱是否正确
		if (!m_userManager.IsEmailMatch(strUsername, strEmail)) {
			g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，邮箱不匹配", "127.0.0.1");
			MessageBox(_T("邮箱不正确！"), _T("错误"), MB_OK | MB_ICONERROR);
			return;
		}

		// 第二步：检查用户审核状态
		int userIndex = m_userManager.FindUser(strUsername);
		if (userIndex != -1) {
			const std::vector<UserInfo>& users = m_userManager.GetUsers();
			const UserInfo& user = users[userIndex];

			// 检查用户审核状态
			if (user.approvalStatus != UserApprovalStatus::APPROVED) {
				if (user.approvalStatus == UserApprovalStatus::PENDING) {
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，账户审核中", "127.0.0.1");
					MessageBox(_T("您的账户正在审核中，无法重置密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
				}
				else if (user.approvalStatus == UserApprovalStatus::REJECTED) {
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，账户申请被拒绝", "127.0.0.1");
					MessageBox(_T("您的账户注册申请已被拒绝，无法重置密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
				}
				else {
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，账户未审核通过", "127.0.0.1");
					MessageBox(_T("您的账户未审核通过，无法重置密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
				}
				return;
			}

			// 第三步：发送验证码到用户邮箱进行二次验证
			if (m_userManager.GetSmtpManager().SendVerificationCode(strUsername, user.email)) {
				// 显示验证码验证对话框
				CVerifyEmailCodeDlg verifyDlg(this, &m_userManager.GetSmtpManager(), strUsername, user.email);
				if (verifyDlg.DoModal() == IDOK && verifyDlg.IsVerified()) {
					// 验证码验证通过
					if (user.username == "admin" || user.username == "audit") {
						// 管理员账户可以直接重置密码
						g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "邮箱验证码验证成功，管理员直接重置密码", "127.0.0.1");
						MessageBox(_T("验证码验证成功！您现在可以重置密码。"), _T("验证通过"), MB_OK | MB_ICONINFORMATION);
						SwitchToResetPassword(strUsername);
					}
					else {
						// 普通用户必须进行密保问题验证
						if (m_userManager.HasSecurityQuestions(strUsername)) {
							// 进入密保问题验证
							g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "邮箱验证码验证成功，准备进行密保问题验证", "127.0.0.1");
							MessageBox(_T("验证码验证成功！接下来需要进行密保问题验证。"), _T("验证通过"), MB_OK | MB_ICONINFORMATION);
							SwitchToSecurityQuestions(strUsername);
						}
						else {
							// 普通用户没有设置密保问题，无法找回密码
							g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，未设置密保问题", "127.0.0.1");
							MessageBox(_T("您的账户未设置密保问题，无法通过此方式找回密码！\n请联系管理员。"),
								_T("错误"), MB_OK | MB_ICONERROR);
							SwitchToLogin();
						}
					}
				}
				else {
					// 验证码验证失败或用户取消
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "邮箱验证码验证失败或用户取消", "127.0.0.1");
					MessageBox(_T("验证码验证失败或已取消！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
					SwitchToLogin();
				}
			}
			else {
				// 发送验证码失败
				g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "发送验证码失败", "127.0.0.1");
				MessageBox(_T("发送验证码失败，请稍后重试！"), _T("错误"), MB_OK | MB_ICONERROR);
			}
		}
		else {
			MessageBox(_T("用户名不存在！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
		break;
	}

	case FORGOT_PASSWORD_BY_PHONE_STATE:
	{
		if (username.IsEmpty() || phone.IsEmpty())
		{
			MessageBox(_T("请输入用户名和手机号！"), _T("提示"), MB_OK | MB_ICONWARNING);
			return;
		}

		std::string strUsername = CStringToString(username);
		std::string strPhone = CStringToString(phone);

		// 🔒 检查用户是否被锁定
		if (m_userManager.IsUserLocked(strUsername)) {
			int userIndex = m_userManager.FindUser(strUsername);
			if (userIndex != -1) {
				const std::vector<UserInfo>& users = m_userManager.GetUsers();
				const UserInfo& user = users[userIndex];

				// 计算剩余锁定时间
				time_t now = time(nullptr);
				struct tm lockout_tm = {};
				// 使用sscanf替代strptime
				sscanf(user.lockoutEndTime.c_str(), "%d-%d-%d %d:%d:%d",
					&lockout_tm.tm_year, &lockout_tm.tm_mon, &lockout_tm.tm_mday,
					&lockout_tm.tm_hour, &lockout_tm.tm_min, &lockout_tm.tm_sec);
				// 调整时间值
				lockout_tm.tm_year -= 1900; // 年份从1900开始
				lockout_tm.tm_mon -= 1;     // 月份从0开始
				time_t lockout_end = mktime(&lockout_tm);
				int remainingTime = static_cast<int>(lockout_end - now);

				if (remainingTime > 0) {
					CString lockMsg;
					lockMsg.Format(_T("您的账户已被锁定，无法使用忘记密码功能！\n请等待 %d 秒后再试。"), remainingTime);
					MessageBox(lockMsg, _T("账户锁定"), MB_OK | MB_ICONWARNING);
					return;
				}
				else {
					// 账户锁定时间已过，记录锁定解除日志
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername,
						"账户锁定时间已过，自动解除锁定", "127.0.0.1");
					// 这里可以添加代码调用解锁方法，例如：m_userManager.UnlockUser(strUsername);
				}
			}
			else {
				g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，账户已锁定", "127.0.0.1");
				MessageBox(_T("您的账户已被锁定，无法使用忘记密码功能！"), _T("账户锁定"), MB_OK | MB_ICONWARNING);
				return;
			}
		}

		// 第一步：验证手机号是否正确
		if (!m_userManager.IsPhoneMatch(strUsername, strPhone)) {
			g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，手机号不匹配", "127.0.0.1");
			MessageBox(_T("手机号不正确！"), _T("错误"), MB_OK | MB_ICONERROR);
			return;
		}

		// 第二步：检查用户审核状态
		int userIndex = m_userManager.FindUser(strUsername);
		if (userIndex != -1) {
			const std::vector<UserInfo>& users = m_userManager.GetUsers();
			const UserInfo& user = users[userIndex];

			// 检查用户审核状态
			if (user.approvalStatus != UserApprovalStatus::APPROVED) {
				if (user.approvalStatus == UserApprovalStatus::PENDING) {
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，账户审核中", "127.0.0.1");
					MessageBox(_T("您的账户正在审核中，无法重置密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
				}
				else if (user.approvalStatus == UserApprovalStatus::REJECTED) {
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，账户申请被拒绝", "127.0.0.1");
					MessageBox(_T("您的账户注册申请已被拒绝，无法重置密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
				}
				else {
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，账户未审核通过", "127.0.0.1");
					MessageBox(_T("您的账户未审核通过，无法重置密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
				}
				return;
			}

			// 第三步：检查是否是管理员账户（admin/audit）
			if (user.username == "admin" || user.username == "audit") {
				// 管理员账户可以直接重置密码（跳过密保验证）
				g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "手机验证成功，管理员直接重置密码", "127.0.0.1");
				MessageBox(_T("手机验证成功！您现在可以重置密码。"), _T("验证通过"), MB_OK | MB_ICONINFORMATION);
				SwitchToResetPassword(strUsername);
			}
			else {
				// 普通用户必须进行密保问题验证
				if (m_userManager.HasSecurityQuestions(strUsername)) {
					// 进入密保问题验证
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "手机验证成功，准备进行密保问题验证", "127.0.0.1");
					MessageBox(_T("手机验证成功！接下来需要进行密保问题验证。"), _T("验证通过"), MB_OK | MB_ICONINFORMATION);
					SwitchToSecurityQuestions(strUsername);
				}
				else {
					// 普通用户没有设置密保问题，无法找回密码
					g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, strUsername, "忘记密码失败，未设置密保问题", "127.0.0.1");
					MessageBox(_T("您的账户未设置密保问题，无法通过此方式找回密码！\n请联系管理员。"),
						_T("错误"), MB_OK | MB_ICONERROR);
					SwitchToLogin();
				}
			}
		}
		break;
	}

	case RESET_PASSWORD_STATE:
	{
		CString newPassword;
		m_editNewPassword.GetWindowText(newPassword);

		if (newPassword.IsEmpty()) {
			MessageBox(_T("请输入新密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
			return;
		}

		std::string strNewPassword = CStringToString(newPassword);

		// 检查新密码复杂度
		if (!m_userManager.CheckPasswordComplexity(strNewPassword)) {
			CString rules = CString(m_userManager.GetPasswordComplexityRules().c_str());
			CString errorMsg;
			g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, m_verifiedUsername, "密码重置失败，新密码不符合复杂度要求", "127.0.0.1");
			errorMsg.Format(_T("新密码不符合复杂度要求！\n\n%s"), static_cast<LPCTSTR>(rules));
			MessageBox(errorMsg, _T("密码强度不足"), MB_OK | MB_ICONWARNING);
			return;
		}

		// 🔧 关键修复：直接传入明文密码，不要先哈希！
		// UpdateUserPassword 内部会根据用户类型选择正确的哈希方法
		// 对于 Lamport 用户：会计算 H^1000(明文 + R)
		// 对于普通用户：会计算 H(明文)

		// 更新密码
		if (m_userManager.UpdateUserPassword(m_verifiedUsername, strNewPassword)) {
			g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, m_verifiedUsername, "密码重置成功", "127.0.0.1");
			m_userManager.SaveLogToDatabase(LogType::FORGOT_PASSWORD, m_verifiedUsername, "密码重置成功", "127.0.0.1");
			MessageBox(_T("密码重置成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
			SwitchToLogin();
		}
		else {
			g_logManager.AddLogEntry(LogType::FORGOT_PASSWORD, m_verifiedUsername, "密码重置失败", "127.0.0.1");
			m_userManager.SaveLogToDatabase(LogType::FORGOT_PASSWORD, m_verifiedUsername, "密码重置失败", "127.0.0.1");
			MessageBox(_T("密码重置失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
		break;
	}

	default:
		break;
	}
}

// 实现 InputBox 函数
BOOL CLogin3Dlg::InputBox(LPCTSTR lpszTitle, LPCTSTR lpszPrompt, CString& value)
{
	// 简化版本：使用现有的编辑框
	// 在实际项目中，应该创建一个自定义输入对话框
	// 这里暂时返回 FALSE，避免编译错误
	return FALSE;
}
void CLogin3Dlg::SwitchToLogin()
{
	m_currentState = LOGIN_STATE;

	// 重置用户名输入框状态
	m_editUsername.EnableWindow(TRUE);
	m_editUsername.SetWindowText(_T(""));
	m_editPassword.SetWindowText(_T(""));
	m_verifiedUsername.clear();

	UpdateUI();
}

void CLogin3Dlg::ShowNormalUserMenu()
{
	// 切换到普通用户操作状态
	m_currentState = NORMAL_USER_OPERATION_STATE;
	UpdateUI();
}
bool CLogin3Dlg::ValidatePasswordComplexity(const CString& password) {
	std::string strPassword = CStringToString(password);
	return m_userManager.CheckPasswordComplexity(strPassword);
}
CLogin3Dlg::PasswordStrength CLogin3Dlg::CheckPasswordStrength(const CString& password)
{
	if (password.IsEmpty()) {
		return WEAK;
	}

	int length = password.GetLength();
	bool hasUpper = false;
	bool hasLower = false;
	bool hasDigit = false;
	bool hasSpecial = false;
	int uniqueChars = 0;
	CString uniqueCharSet;

	// 分析密码特征
	for (int i = 0; i < length; i++) {
		TCHAR c = password[i];

		if (std::isupper(c)) hasUpper = true;
		else if (std::islower(c)) hasLower = true;
		else if (std::isdigit(c)) hasDigit = true;
		else if (std::ispunct(c)) hasSpecial = true;

		// 统计唯一字符
		if (uniqueCharSet.Find(c) == -1) {
			uniqueCharSet += c;
			uniqueChars++;
		}
	}

	// 计算分数
	int score = 0;

	// 长度分数
	if (length >= 8) score += 1;
	if (length >= 12) score += 1;
	if (length >= 16) score += 1;

	// 字符类型分数
	int charTypeCount = 0;
	if (hasUpper) charTypeCount++;
	if (hasLower) charTypeCount++;
	if (hasDigit) charTypeCount++;
	if (hasSpecial) charTypeCount++;

	if (charTypeCount >= 2) score += 1;
	if (charTypeCount >= 3) score += 1;
	if (charTypeCount >= 4) score += 1;

	// 唯一字符比例
	double uniqueRatio = (double)uniqueChars / length;
	if (uniqueRatio > 0.7) score += 1;
	if (uniqueRatio > 0.9) score += 1;

	// 根据分数确定强度等级
	if (score >= 7) return VERY_STRONG;
	if (score >= 5) return STRONG;
	if (score >= 3) return MEDIUM;
	return WEAK;
}

CString CLogin3Dlg::GetPasswordStrengthText(PasswordStrength strength)
{
	switch (strength) {
	case WEAK:        return _T("弱");
	case MEDIUM:      return _T("中");
	case STRONG:      return _T("强");
	case VERY_STRONG: return _T("很强");
	default:          return _T("未知");
	}
}


// 密码输入框变化事件处理
void CLogin3Dlg::OnEnChangeEditPassword()
{
	// 只在注册界面显示密码强度
	if (m_currentState == REGISTER_STATE) {
		CString password;
		m_editPassword.GetWindowText(password);
		UpdatePasswordStrengthDisplay(password);
	}
}

void CLogin3Dlg::OnEnChangeEditNewPassword()
{
	// 只在重置密码界面显示密码强度
	if (m_currentState == RESET_PASSWORD_STATE) {
		CString password;
		m_editNewPassword.GetWindowText(password);
		UpdatePasswordStrengthDisplay(password);
	}
}
void CLogin3Dlg::UpdatePasswordStrengthDisplay(const CString& password)
{
	PasswordStrength strength = CheckPasswordStrength(password);

	// 更新进度条
	m_progressPasswordStrength.SetPos((strength + 1) * 25); // 0-100%

	// 更新显示文本和进度条颜色
	CString displayText;
	COLORREF barColor = RGB(255, 0, 0); // 默认红色

	switch (strength) {
	case WEAK:
		displayText = _T("密码强度: 弱 (不安全)");
		barColor = RGB(255, 0, 0); // 红色
		break;
	case MEDIUM:
		displayText = _T("密码强度: 中 (一般)");
		barColor = RGB(255, 165, 0); // 橙色
		break;
	case STRONG:
		displayText = _T("密码强度: 强 (安全)");
		barColor = RGB(0, 128, 0); // 绿色
		break;
	case VERY_STRONG:
		displayText = _T("密码强度: 很强 (非常安全)");
		barColor = RGB(0, 100, 0); // 深绿色
		break;
	}

	// 设置进度条颜色
	m_progressPasswordStrength.SetBarColor(barColor);

	// 更新显示文本
	m_staticPasswordStrength.SetWindowText(displayText);

	// 强制重绘
	m_progressPasswordStrength.RedrawWindow();
	m_staticPasswordStrength.RedrawWindow();
}

// 文件管理按钮处理
void CLogin3Dlg::OnBnClickedBtnFileManager()
{
	if (m_currentLoggedInUsername.empty())
	{
		MessageBox(_T("请先登录！"), _T("提示"), MB_ICONWARNING);
		return;
	}
	
	// 设置当前用户
	m_dacClient->SetCurrentUser(m_currentLoggedInUsername);
	
	// 打开文件管理对话框
	FileManagerDlg dlg(m_userManager.m_networkManager, *m_dacClient, m_currentLoggedInUsername, this);
	dlg.DoModal();
}
