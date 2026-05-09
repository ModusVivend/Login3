#pragma once

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN            // 从 Windows 头中排除极少使用的资料
#endif

#include "targetver.h"

#define _ATL_CSTRING_EXPLICIT_CONSTRUCTORS      // 某些 CString 构造函数将是显式的

// 关闭 MFC 的一些常见且经常可放心忽略的隐藏警告消息
#define _AFX_ALL_WARNINGS

#include <afxwin.h>         // MFC 核心组件和标准组件
#include <afxext.h>         // MFC 扩展


#include <afxdisp.h>        // MFC 自动化类



#ifndef _AFX_NO_OLE_SUPPORT
#include <afxdtctl.h>           // MFC 对 Internet Explorer 4 公共控件的支持
#endif
#ifndef _AFX_NO_AFXCMN_SUPPORT
#include <afxcmn.h>             // MFC 对 Windows 公共控件的支持
#endif // _AFX_NO_AFXCMN_SUPPORT

#include <afxcontrolbars.h>     // MFC 支持功能区和控制条

// 添加数据库支持
#include <afxdb.h>              // MFC 数据库类

// Debug输出辅助：UTF-8 → UTF-16，解决OutputDebugStringA中文乱码
#ifdef _DEBUG
#include <string>
inline void DebugOutput(const char* msg) {
    int len = MultiByteToWideChar(CP_UTF8, 0, msg, -1, nullptr, 0);
    if (len > 0) {
        std::wstring wstr(len, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, msg, -1, &wstr[0], len);
        OutputDebugStringW(wstr.c_str());
    }
}
inline void DebugOutput(const std::string& msg) { DebugOutput(msg.c_str()); }
#else
#define DebugOutput(msg)
#endif

// ADO编码辅助：UTF-8 ↔ UTF-16，解决SQL Server中文乱码
#include <string>
inline std::string WideToUtf8(const wchar_t* wstr) {
    if (wstr == nullptr) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return "";
    std::string result(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr, -1, &result[0], len, nullptr, nullptr);
    return result;
}
inline std::string WideToUtf8(const _bstr_t& bstr) { return WideToUtf8(static_cast<const wchar_t*>(bstr)); }
inline std::wstring Utf8ToWide(const char* utf8) {
    if (utf8 == nullptr) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    if (len <= 1) return L"";
    std::wstring result(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, &result[0], len);
    return result;
}

#ifdef _UNICODE
#if defined _M_IX86
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
#elif defined _M_X64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#else
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#endif