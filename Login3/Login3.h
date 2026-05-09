// Login3.h: PROJECT_NAME 应用程序的主头文件
//

#pragma once

#ifndef __AFXWIN_H__
	#error "在包含此文件之前包含"pch.h""
#endif

#include "resource.h"		// 主符号
#include "Log.h"            // 添加日志管理器头文件

// 声明全局日志管理器
extern LogManager g_logManager;

// 定义全局OTP提供者类
class GlobalOTPProvider {
public:
    bool SendOTP(const std::string& target, const std::string& type, const std::string& purpose);
    bool VerifyOTP(const std::string& target, const std::string& otp, const std::string& type, const std::string& purpose);
    GlobalOTPProvider() = default;
};

// 声明全局OTP提供者实例
extern GlobalOTPProvider g_otpProvider;

// CLogin3App:
// 有关此类的实现，请参阅 Login3.cpp
//

class CLogin3App : public CWinApp
{
public:
	CLogin3App();

// 重写
public:
	virtual BOOL InitInstance();

// 实现

	DECLARE_MESSAGE_MAP()
};

extern CLogin3App theApp;