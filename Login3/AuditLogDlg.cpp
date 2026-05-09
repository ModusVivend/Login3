﻿
#include "pch.h"
#include "framework.h"
#include "Login3.h"
#include "AuditLogDlg.h"
#include "afxdialogex.h"
#include "Log.h"
#include <fstream>
#include <algorithm>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// CAuditLogDlg 对话框

IMPLEMENT_DYNAMIC(CAuditLogDlg, CDialogEx)

CAuditLogDlg::CAuditLogDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_AUDIT_LOG_DLG, pParent)
	, m_pLogManager(nullptr)  // 修正成员变量名
	, m_pUserManager(nullptr)  // 修正成员变量名
{

}

CAuditLogDlg::~CAuditLogDlg()
{
}

void CAuditLogDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_STATIC_LOGIN_INFO, m_staticLoginInfo);
	DDX_Control(pDX, IDC_STATIC_LOGIN_DETAILS, m_staticLoginDetails);
	DDX_Control(pDX, IDC_LIST_LOGS, m_listLogs);
	DDX_Control(pDX, IDC_COMBO_LOG_USER_TYPE, m_comboUserType);
	DDX_Control(pDX, IDC_COMBO_OPERATION_TYPE, m_comboOperationType);
	DDX_Control(pDX, IDC_EDIT_START_DATE, m_editStartDate);
	DDX_Control(pDX, IDC_EDIT_END_DATE, m_editEndDate);
	DDX_Control(pDX, IDC_EDIT_LOG_USERNAME, m_editUsername);
	DDX_Control(pDX, IDC_BTN_FILTER, m_btnFilter);
	DDX_Control(pDX, IDC_BTN_EXPORT, m_btnExport);
	DDX_Control(pDX, IDC_BTN_CLEAR, m_btnClear);
	DDX_Control(pDX, IDC_BTN_LOG_REFRESH, m_btnRefresh);
	DDX_Control(pDX, IDC_EDIT_CURRENT_PASSWORD, m_editCurrentPassword);
	DDX_Control(pDX, IDC_EDIT_NEW_PASSWORD, m_editNewPassword);
	DDX_Control(pDX, IDC_EDIT_CONFIRM_PASSWORD, m_editConfirmPassword);
	DDX_Control(pDX, IDC_BTN_CHANGE_PASSWORD, m_btnChangePassword);
	// 不再使用退出登录按钮，已移除绑定
	
}

BEGIN_MESSAGE_MAP(CAuditLogDlg, CDialogEx)
	ON_BN_CLICKED(IDC_BTN_CLEAR, &CAuditLogDlg::OnBnClickedBtnClear)
	ON_BN_CLICKED(IDC_BTN_EXPORT, &CAuditLogDlg::OnBnClickedBtnExport)
	ON_BN_CLICKED(IDC_BTN_FILTER, &CAuditLogDlg::OnBnClickedBtnFilter)
	ON_BN_CLICKED(IDC_BTN_LOG_REFRESH, &CAuditLogDlg::OnBnClickedBtnRefresh)
	ON_CBN_SELCHANGE(IDC_COMBO_LOG_USER_TYPE, &CAuditLogDlg::OnCbnSelchangeComboLogType)
	ON_EN_CHANGE(IDC_EDIT_LOG_USERNAME, &CAuditLogDlg::OnEnChangeEditLogUsername)
	ON_BN_CLICKED(IDC_BTN_CHANGE_PASSWORD, &CAuditLogDlg::OnBnClickedBtnChangePassword)
	// 退出登录按钮消息映射已移除
END_MESSAGE_MAP()


BOOL CAuditLogDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// 获取当前用户信息
	CString loginDetails;
	loginDetails.Format(_T("当前用户: %s (类型: %s)"),
		CString(m_currentUser.username.c_str()),
		CString(m_pUserManager->GetUserTypeString(m_currentUser.userType).c_str()));
	// 添加空值检查
	if (m_staticLoginDetails.m_hWnd != NULL)
		m_staticLoginDetails.SetWindowText(loginDetails);

	// 初始化日志列表
	InitLogList();

	// 填充日志类型组合框
	FillLogTypeCombo();

	// 显示用户类型组合框和标签（功能重复）
	// 添加空值检查
	if (m_comboUserType.m_hWnd != NULL)
		m_comboUserType.ShowWindow(SW_SHOW);
	// 获取并显示用户类型标签
	CWnd* pUserTypeLabel = GetDlgItem(IDC_STATIC_LOG_USER_TYPE);
	if (pUserTypeLabel) {
		pUserTypeLabel->ShowWindow(SW_SHOW);
	}

	// 初始化修改密码区域
	InitChangePasswordSection();

	// 更新日志列表
	UpdateLogList();

	return TRUE;
}

void CAuditLogDlg::InitLogList()
{
	// 添加空值检查，避免控件未初始化导致断言失败
	if (m_listLogs.m_hWnd != NULL)
	{
		// 设置列表控件样式
		m_listLogs.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

		// 添加列
		m_listLogs.InsertColumn(0, _T("时间"), LVCFMT_LEFT, 150);
		m_listLogs.InsertColumn(1, _T("类型"), LVCFMT_LEFT, 100);
		m_listLogs.InsertColumn(2, _T("用户名"), LVCFMT_LEFT, 100);
		m_listLogs.InsertColumn(3, _T("详细信息"), LVCFMT_LEFT, 200);
		m_listLogs.InsertColumn(4, _T("IP地址"), LVCFMT_LEFT, 120);
	}
}

void CAuditLogDlg::UpdateLogList()
{
	if (!m_pLogManager) return;

	// 添加空值检查，避免控件未初始化导致断言失败
	if (m_listLogs.m_hWnd == NULL) return;

	// 清空现有项目
	m_listLogs.DeleteAllItems();

	// 获取时间范围过滤条件
	CString strStartDate, strEndDate;
	m_editStartDate.GetWindowText(strStartDate);
	m_editEndDate.GetWindowText(strEndDate);

	// 转换为适合SQL查询的格式
	std::string startDate = "", endDate = "";
	if (!strStartDate.IsEmpty()) {
		startDate = ConvertDateToSQLFormat(strStartDate);
	}
	if (!strEndDate.IsEmpty()) {
		// 对于结束日期，添加当天的结束时间
		endDate = ConvertDateToSQLFormat(strEndDate) + " 23:59:59";
	}

	// 从数据库或日志管理器加载日志（优先使用数据库）
	std::vector<LogEntry> logs;
	if (m_pUserManager && m_pUserManager->IsDatabaseConnected()) {
		logs = m_pUserManager->LoadLogsFromDatabase(startDate, endDate);
	}
	else {
		logs = m_pLogManager->GetLogs();
	}

	// 获取筛选条件 - 同时使用操作类型、用户类型和用户名过滤
	CString selectedOperationType;
	m_comboOperationType.GetWindowText(selectedOperationType);

	CString selectedUserType;
	m_comboUserType.GetWindowText(selectedUserType);

	CString usernameFilter;
	m_editUsername.GetWindowText(usernameFilter);

	// 添加日志条目到列表
	int index = 0;
	for (const auto& log : logs) {
		// 应用筛选条件
		std::string logTypeStr = m_pLogManager->GetLogTypeString(log.type);

		// 操作类型筛选
		if (selectedOperationType != _T("全部") && !selectedOperationType.IsEmpty()) {
			CString cSelectedOpType(selectedOperationType);
			CString cLogTypeStr(logTypeStr.c_str());
			if (cLogTypeStr != cSelectedOpType) {
				continue;
			}
		}

		// 用户类型筛选（与操作类型功能重复）
		if (selectedUserType != _T("全部") && !selectedUserType.IsEmpty()) {
			// 这里使用用户名或日志详情来推断用户类型（功能重复的示例）
			if ((selectedUserType == _T("安全管理员") && log.username != "admin") ||
				(selectedUserType == _T("审计管理员") && log.username != "audit") ||
				(selectedUserType == _T("普通用户") && (log.username == "admin" || log.username == "audit"))) {
				continue;
			}
		}

		// 用户名筛选
		if (!usernameFilter.IsEmpty()) {
			// 将std::string转换为CString进行比较
			CString cUsernameFilter(usernameFilter);
			CString cLogUsername(log.username.c_str());
			if (cLogUsername.Find(cUsernameFilter) == -1) {
				continue;
			}
		}

		// 插入行
		CString timeStr(log.timestamp.c_str());
		CString typeStr(logTypeStr.c_str());
		CString userStr(log.username.c_str());
		CString detailStr(log.details.c_str());
		CString ipStr(log.ipAddress.c_str());

		m_listLogs.InsertItem(index, timeStr);
		m_listLogs.SetItemText(index, 1, typeStr);
		m_listLogs.SetItemText(index, 2, userStr);
		m_listLogs.SetItemText(index, 3, detailStr);
		m_listLogs.SetItemText(index, 4, ipStr);

		index++;
	}
}
void CAuditLogDlg::FillLogTypeCombo()
{
	// 添加空值检查，避免控件未初始化导致断言失败
	if (m_comboOperationType.m_hWnd != NULL)
	{
		// 初始化操作类型组合框
		m_comboOperationType.ResetContent();
		m_comboOperationType.AddString(_T("全部"));
		m_comboOperationType.AddString(_T("登录"));
		m_comboOperationType.AddString(_T("注册"));
		m_comboOperationType.AddString(_T("忘记密码"));
		m_comboOperationType.AddString(_T("通过手机找回"));
		m_comboOperationType.AddString(_T("管理员访问"));
		m_comboOperationType.SetCurSel(0);  // 默认选择"全部"
	}

	// 添加空值检查，避免控件未初始化导致断言失败
	if (m_comboUserType.m_hWnd != NULL)
	{
		// 初始化用户类型组合框（与操作类型功能重复）
		m_comboUserType.ResetContent();
		m_comboUserType.AddString(_T("全部"));
		m_comboUserType.AddString(_T("普通用户"));
		m_comboUserType.AddString(_T("安全管理员"));
		m_comboUserType.AddString(_T("审计管理员"));
		m_comboUserType.SetCurSel(0);  // 默认选择"全部"
	}
}

void CAuditLogDlg::ExportLogsToFile()
{
	// 添加空值检查，确保必要的控件已初始化
	if (m_editStartDate.m_hWnd == NULL || m_editEndDate.m_hWnd == NULL) return;

	// 获取时间范围过滤条件
	CString strStartDate, strEndDate;
	m_editStartDate.GetWindowText(strStartDate);
	m_editEndDate.GetWindowText(strEndDate);

	// 转换为适合SQL查询的格式
	std::string startDate = "", endDate = "";
	if (!strStartDate.IsEmpty()) {
		startDate = ConvertDateToSQLFormat(strStartDate);
	}
	if (!strEndDate.IsEmpty()) {
		// 对于结束日期，添加当天的结束时间
		endDate = ConvertDateToSQLFormat(strEndDate) + " 23:59:59";
	}

	// 创建文件保存对话框
	CFileDialog fileDlg(FALSE, _T("txt"), _T("audit_logs.txt"),
		OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
		_T("文本文件 (*.txt)|*.txt|所有文件 (*.*)|*.*||"));

	if (fileDlg.DoModal() == IDOK) {
		CString filePath = fileDlg.GetPathName();

		// 向文件写入
		std::ofstream file(filePath);
		if (file.is_open()) {
			// 写入头部
			file << "时间\t类型\t用户名\t详细信息\tIP地址\n";

			// 获取符合时间范围的日志
			std::vector<LogEntry> logs;
			if (m_pUserManager && m_pUserManager->IsDatabaseConnected()) {
				logs = m_pUserManager->LoadLogsFromDatabase(startDate, endDate);
			}
			else if (m_pLogManager) {
				logs = m_pLogManager->GetLogs();
			}
			
			for (const auto& log : logs) {
				std::string logTypeStr = m_pLogManager->GetLogTypeString(log.type);
				file << log.timestamp << "\t"
					<< logTypeStr << "\t"
					<< log.username << "\t"
					<< log.details << "\t"
					<< log.ipAddress << "\n";
			}

			file.close();
			
			// 记录日志导出操作
			std::string logDetails = "审计管理员导出日志到文件: " + std::string(CT2A(filePath.GetString()));
			if (m_pLogManager) {
				m_pLogManager->AddLogEntry(LogType::ADMIN_ACCESS, m_currentUser.username.c_str(), logDetails, "127.0.0.1");
			}
			if (m_pUserManager) {
				m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentUser.username.c_str(), logDetails, "127.0.0.1");
			}

			// 显示成功信息
			MessageBox(_T("日志导出成功！"), _T("导出日志"), MB_OK | MB_ICONINFORMATION);
		}
		else {
			// 显示错误信息
			MessageBox(_T("无法打开文件进行写入，可能是权限不足或磁盘空间不足。"), _T("导出日志"), MB_OK | MB_ICONERROR);
		}
	}
}

void CAuditLogDlg::ClearFilterFields()
{
	m_editStartDate.SetWindowText(_T(""));
	m_editEndDate.SetWindowText(_T(""));
	m_comboUserType.SetCurSel(0);
	m_comboOperationType.SetCurSel(0);
	m_editUsername.SetWindowText(_T(""));
}

void CAuditLogDlg::OnBnClickedBtnFilter()
{
	// 添加空值检查，确保必要的控件和管理器已初始化
	if (m_pLogManager && m_listLogs.m_hWnd != NULL)
	{
		UpdateLogList();
	}
}

void CAuditLogDlg::OnBnClickedBtnExport()
{
	// 添加空值检查，确保必要的管理器已初始化
	if (m_pLogManager)
	{
		ExportLogsToFile();
	}
}
	// 辅助函数：将日期字符串转换为SQL格式 (YYYY-MM-DD)
	std::string CAuditLogDlg::ConvertDateToSQLFormat(const CString & dateStr)
	{
		// 假设用户输入的格式为 "YYYY-MM-DD"，如果需要支持其他格式，可以在这里进行解析
		// 正确地将CString转换为std::string
		return CT2A(dateStr.GetString());
	}

	void CAuditLogDlg::OnBnClickedBtnClear()
	{
		if (!m_pLogManager || m_listLogs.m_hWnd == NULL) return;

		// 确认清除操作
		if (MessageBox(_T("确认要清除所有日志记录吗？此操作不可恢复。"),
			_T("清除日志"), MB_YESNO | MB_ICONQUESTION) == IDYES) {

			// 记录日志清除操作
			std::string logDetails = "审计管理员清除所有日志记录";
			if (m_pLogManager) {
				m_pLogManager->AddLogEntry(LogType::ADMIN_ACCESS, m_currentUser.username.c_str(), logDetails, "127.0.0.1");
			}
			if (m_pUserManager) {
				m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentUser.username.c_str(), logDetails, "127.0.0.1");
			}

			// 清除日志
			m_pLogManager->ClearLogs();

			// 更新显示
			UpdateLogList();

			// 显示成功信息
			MessageBox(_T("日志已清空。"), _T("清除日志"), MB_OK | MB_ICONINFORMATION);
		}
	}

	void CAuditLogDlg::OnBnClickedBtnRefresh()
	{
		// 添加空值检查，确保必要的控件和管理器已初始化
		if (m_pLogManager && m_listLogs.m_hWnd != NULL)
		{
			UpdateLogList();
		}
	}
	void CAuditLogDlg::OnCbnSelchangeComboLogType()
	{
		// 添加空值检查，确保必要的控件和管理器已初始化
		if (m_pLogManager && m_listLogs.m_hWnd != NULL)
		{
			UpdateLogList();
		}
	}
void CAuditLogDlg::OnEnChangeEditLogUsername()
{
	// 添加空值检查，确保必要的控件和管理器已初始化
	if (!m_pLogManager || m_listLogs.m_hWnd == NULL) return;

	// 延迟更新以避免频繁刷新
	static DWORD lastUpdate = 0;
	DWORD currentTime = GetTickCount();

	if (currentTime - lastUpdate > 500) {  // 500ms延迟
		UpdateLogList();
		lastUpdate = currentTime;
	}
}
// 初始化修改密码区域
void CAuditLogDlg::InitChangePasswordSection()
{
	// 设置修改密码区域的标题
	CString passwordSectionTitle;
	passwordSectionTitle.Format(_T("修改密码 - %s"), CString(m_currentUser.username.c_str()));

	// 如果有静态文本控件显示这个标题，可以设置
	// GetDlgItem(IDC_STATIC_CHANGE_PASSWORD)->SetWindowText(passwordSectionTitle);

	// 清空密码输入框，添加空值检查
	if (m_editCurrentPassword.m_hWnd != NULL)
		m_editCurrentPassword.SetWindowText(_T(""));
	if (m_editNewPassword.m_hWnd != NULL)
		m_editNewPassword.SetWindowText(_T(""));
	if (m_editConfirmPassword.m_hWnd != NULL)
		m_editConfirmPassword.SetWindowText(_T(""));

	// 设置修改密码按钮文本，添加空值检查
	if (m_btnChangePassword.m_hWnd != NULL)
		m_btnChangePassword.SetWindowText(_T("修改密码"));
}

// 验证密码修改输入
bool CAuditLogDlg::ValidatePasswordChange()
{
	// 添加空值检查，确保必要的控件和管理器已初始化
	if (m_editCurrentPassword.m_hWnd == NULL || 
		m_editNewPassword.m_hWnd == NULL || 
		m_editConfirmPassword.m_hWnd == NULL ||
		!m_pUserManager) return false;

	CString currentPassword, newPassword, confirmPassword;
	m_editCurrentPassword.GetWindowText(currentPassword);
	m_editNewPassword.GetWindowText(newPassword);
	m_editConfirmPassword.GetWindowText(confirmPassword);

	if (currentPassword.IsEmpty()) {
		MessageBox(_T("请输入当前密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
		m_editCurrentPassword.SetFocus();
		return false;
	}

	if (newPassword.IsEmpty()) {
		MessageBox(_T("请输入新密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
		m_editNewPassword.SetFocus();
		return false;
	}

	if (confirmPassword.IsEmpty()) {
		MessageBox(_T("请确认新密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
		m_editConfirmPassword.SetFocus();
		return false;
	}

	if (newPassword != confirmPassword) {
		MessageBox(_T("新密码和确认密码不一致！"), _T("提示"), MB_OK | MB_ICONWARNING);
		m_editNewPassword.SetWindowText(_T(""));
		m_editConfirmPassword.SetWindowText(_T(""));
		m_editNewPassword.SetFocus();
		return false;
	}

	// 检查新密码复杂度
	std::string strNewPassword = CT2A(newPassword);
	if (!m_pUserManager->CheckPasswordComplexity(strNewPassword)) {
		CString rules = CString(m_pUserManager->GetPasswordComplexityRules().c_str());
		CString errorMsg;
		errorMsg.Format(_T("新密码不符合复杂度要求！\n\n%s"), static_cast<LPCTSTR>(rules));
		MessageBox(errorMsg, _T("密码强度不足"), MB_OK | MB_ICONWARNING);
		return false;
	}

	return true;
}

// 修改密码
void CAuditLogDlg::ChangePassword()
{
	// 添加空值检查，确保必要的控件和管理器已初始化
	if (m_editNewPassword.m_hWnd == NULL || m_editCurrentPassword.m_hWnd == NULL || !m_pUserManager) return;

	if (!ValidatePasswordChange()) {
		return;
	}

	CString currentPassword, newPassword;
	m_editCurrentPassword.GetWindowText(currentPassword);
	m_editNewPassword.GetWindowText(newPassword);

	std::string strCurrentPassword = CT2A(currentPassword);
	std::string strNewPassword = CT2A(newPassword);

	// 验证当前密码（使用专用方法，不修改用户状态）
	if (!m_pUserManager->VerifyCurrentPassword(m_currentUser.username, strCurrentPassword)) {
		MessageBox(_T("当前密码不正确！"), _T("错误"), MB_OK | MB_ICONERROR);
		m_editCurrentPassword.SetWindowText(_T(""));
		m_editCurrentPassword.SetFocus();
		return;
	}

	// 🔧 关键修复：检查新密码是否与旧密码相同的逻辑由 UpdateUserPassword 内部处理
	// 不要在这里提前哈希，否则会导致 Lamport 用户的密码被哈希两次

	// 确认修改
	if (MessageBox(_T("确认要修改密码吗？"), _T("确认修改"), MB_YESNO | MB_ICONQUESTION) != IDYES) {
		return;
	}

	// 🔧 关键修复：直接传入明文密码，让 UpdateUserPassword 来处理哈希
	// audit管理员现在也使用 Lamport 机制，必须按照与普通用户相同的逻辑
	// UpdateUserPassword 会自动检测是否为 useMultipleHash 用户并正确处理
	if (m_pUserManager->UpdateUserPassword(m_currentUser.username, strNewPassword)) {
		// 记录审计日志
		std::string logDetails = "审计管理员修改了自己的密码";
		if (m_pLogManager) {
			m_pLogManager->AddLogEntry(LogType::ADMIN_ACCESS, m_currentUser.username, logDetails, "127.0.0.1");
		}
		if (m_pUserManager) {
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentUser.username, logDetails, "127.0.0.1");
		}

		MessageBox(_T("密码修改成功！请使用新密码登录。"), _T("提示"), MB_OK | MB_ICONINFORMATION);

		// 清空密码输入框
		m_editCurrentPassword.SetWindowText(_T(""));
		m_editNewPassword.SetWindowText(_T(""));
		m_editConfirmPassword.SetWindowText(_T(""));
	}
	else {
		MessageBox(_T("密码修改失败！"), _T("错误"), MB_OK | MB_ICONERROR);
	}
}

// 修改密码按钮处理函数
void CAuditLogDlg::OnBnClickedBtnChangePassword()
{
	// 添加空值检查，确保必要的控件已初始化
	if (m_editCurrentPassword.m_hWnd != NULL && 
		m_editNewPassword.m_hWnd != NULL && 
		m_editConfirmPassword.m_hWnd != NULL &&
		m_pUserManager)
	{
		// 执行密码修改
		ChangePassword();
	}

// 退出登录按钮处理函数已移除
} // CAuditLogDlg类的结束大括号
 