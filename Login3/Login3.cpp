// Login3.cpp: 定义应用程序的类行为。
//

#include "pch.h"
#include "framework.h"
#include "Login3.h"
#include "Login3Dlg.h"
#include "Log.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif
#include <iostream>


// CLogin3App

BEGIN_MESSAGE_MAP(CLogin3App, CWinApp)
	ON_COMMAND(ID_HELP, &CWinApp::OnHelp)
END_MESSAGE_MAP()


// CLogin3App 构造

CLogin3App::CLogin3App()
{
	// 支持重新启动管理器
	m_dwRestartManagerSupportFlags = AFX_RESTART_MANAGER_SUPPORT_RESTART;

	// TODO: 在此处添加构造代码，
	// 将所有重要的初始化放置在 InitInstance 中
}


// 唯一的 CLogin3App 对象

CLogin3App theApp;

// 定义全局日志管理器
LogManager g_logManager;

// 定义全局OTP提供者实例
GlobalOTPProvider g_otpProvider;

// 实现GlobalOTPProvider的方法
bool GlobalOTPProvider::SendOTP(const std::string& target, const std::string& type, const std::string& purpose) {
    // 简化实现，实际项目中应该集成真实的OTP发送服务
    std::cout << "[全局OTP发送]" << std::endl;
    std::cout << "目标: " << target << std::endl;
    std::cout << "类型: " << type << std::endl;
    std::cout << "目的: " << purpose << std::endl;
    
    // 模拟成功发送
    return true;
}

bool GlobalOTPProvider::VerifyOTP(const std::string& target, const std::string& otp, const std::string& type, const std::string& purpose) {
    // 简化实现，实际项目中应该调用真实的OTP验证逻辑
    // 这里假设所有6位数字OTP都是有效的
    if (otp.length() == 6 && isdigit(otp[0])) {
        return true;
    }
    return false;
}


// CLogin3App 初始化

BOOL CLogin3App::InitInstance()
{
	// 如果一个运行在 Windows XP 上的应用程序清单指定要
	// 使用 ComCtl32.dll 版本 6 或更高版本来启用可视化方式，
	//则需要 InitCommonControlsEx()。  否则，将无法创建窗口。
	INITCOMMONCONTROLSEX InitCtrls;
	InitCtrls.dwSize = sizeof(InitCtrls);
	// 将它设置为包括所有要在应用程序中使用的
	// 公共控件类。
	InitCtrls.dwICC = ICC_WIN95_CLASSES;
	InitCommonControlsEx(&InitCtrls);

	CWinApp::InitInstance();


	AfxEnableControlContainer();

	// 创建 shell 管理器，以防对话框包含
	// 任何 shell 树视图控件或 shell 列表视图控件。
	CShellManager *pShellManager = new CShellManager;

	// 激活"Windows Native"视觉管理器，以便在 MFC 控件中启用主题
	CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerWindows));

	// 标准初始化
	// 如果未使用这些功能并希望减小
	// 最终可执行文件的大小，则应移除下列
	// 不需要的特定初始化例程
	// 更改用于存储设置的注册表项
	// TODO: 应适当修改该字符串，
	// 例如修改为公司或组织名
	SetRegistryKey(_T("应用程序向导生成的本地应用程序"));

	// 添加程序启动日志
	g_logManager.AddLogEntry(LogType::LOGIN, "system", "程序启动", "127.0.0.1");

	CLogin3Dlg dlg;
	m_pMainWnd = &dlg;
	INT_PTR nResponse = dlg.DoModal();
	if (nResponse == IDOK)
	{
		// TODO: 在此放置处理何时用
		//  "确定" 来关闭对话框的代码
	}
	else if (nResponse == IDCANCEL)
	{
		// TODO: 在此放置处理何时用
		//  "取消" 来关闭对话框的代码
	}
	else if (nResponse == -1)
	{
		TRACE(traceAppMsg, 0, "警告: 对话框创建失败，应用程序将意外终止。\n");
		TRACE(traceAppMsg, 0, "警告: 如果您在对话框上使用 MFC 控件，则无法 #define _AFX_NO_MFC_CONTROLS_IN_DIALOGS。\n");
	}

	// 删除上面创建的 shell 管理器。
	if (pShellManager != nullptr)
	{
		delete pShellManager;
	}

#if !defined(_AFXDLL) && !defined(_AFX_NO_MFC_CONTROLS_IN_DIALOGS)
	ControlBarCleanUp();
#endif

	// 添加程序关闭日志
	g_logManager.AddLogEntry(LogType::LOGIN, "system", "程序关闭", "127.0.0.1");
	
	// 由于对话框已关闭，所以将返回 FALSE 以便退出应用程序，
	//  而不是启动应用程序的消息泵。
	return FALSE;
}