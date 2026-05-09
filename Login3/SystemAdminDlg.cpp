#include "pch.h"
#include "Login3.h"
#include "SystemAdminDlg.h"
#include "afxdialogex.h"
#include "InputDialog.h"
#include "FilePermissionManagerDlg.h"

IMPLEMENT_DYNAMIC(CSystemAdminDlg, CDialogEx)

CSystemAdminDlg::CSystemAdminDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_SYSTEM_ADMIN_DLG, pParent)
	, m_pUserManager(nullptr)
	, m_pDACClient(nullptr)
	, m_selectedUserIndex(-1)
	, m_currentUserRole(UserRole::SystemAdministrator)
	, m_currentUserLabel(SecurityLabel::Internal)
	, m_accessMode(AccessMode::DAC)
{
}

CSystemAdminDlg::~CSystemAdminDlg()
{
}

void CSystemAdminDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LIST_USERS_SYSADMIN, m_listUsers);
	DDX_Control(pDX, IDC_BTN_REFRESH_SYSADMIN, m_btnRefresh);
	DDX_Control(pDX, IDC_BTN_SET_ROLE_SYSADMIN, m_btnSetRole);
	DDX_Control(pDX, IDC_BTN_BATCH_SET_ROLE_SYSADMIN, m_btnBatchSetRole);
	DDX_Control(pDX, IDC_BTN_PERM_MANAGER_SYSADMIN, m_btnPermManager);
}

BEGIN_MESSAGE_MAP(CSystemAdminDlg, CDialogEx)
	ON_BN_CLICKED(IDC_BTN_REFRESH_SYSADMIN, &CSystemAdminDlg::OnBnClickedBtnRefresh)
	ON_BN_CLICKED(IDC_BTN_SET_ROLE_SYSADMIN, &CSystemAdminDlg::OnBnClickedBtnSetRole)
	ON_BN_CLICKED(IDC_BTN_BATCH_SET_ROLE_SYSADMIN, &CSystemAdminDlg::OnBnClickedBtnBatchSetRole)
	ON_BN_CLICKED(IDC_BTN_PERM_MANAGER_SYSADMIN, &CSystemAdminDlg::OnBnClickedBtnPermManager)
	ON_NOTIFY(NM_CLICK, IDC_LIST_USERS_SYSADMIN, &CSystemAdminDlg::OnNMClickListUsers)
END_MESSAGE_MAP()

BOOL CSystemAdminDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// 设置按钮文本
	m_btnRefresh.SetWindowText(_T("刷新"));
	m_btnSetRole.SetWindowText(_T("设置角色"));
	m_btnBatchSetRole.SetWindowText(_T("批量设置角色"));
	m_btnPermManager.SetWindowText(_T("权限管理"));
	if (m_pDACClient) {
		m_pDACClient->GetAccessMode(m_accessMode);
	}

	// 初始化用户列表
	InitUserList();

	// 更新用户列表显示
	UpdateUserList();

	// 统一按模式更新按钮
	UpdateButtonVisibility();

	// 设置窗口标题
	SetWindowText(_T("系统管理员 - 角色与权限管理"));

	return TRUE;
}

void CSystemAdminDlg::InitUserList()
{
	// 设置列表控件的扩展样式
	m_listUsers.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES);

	// 添加列
	m_listUsers.InsertColumn(0, _T("用户名"), LVCFMT_LEFT, 120);
	m_listUsers.InsertColumn(1, _T("用户类型"), LVCFMT_LEFT, 100);
	m_listUsers.InsertColumn(2, _T("角色"), LVCFMT_LEFT, 120);
	m_listUsers.InsertColumn(3, _T("密级"), LVCFMT_LEFT, 100);
}

void CSystemAdminDlg::UpdateUserList()
{
	// 清空列表
	m_listUsers.DeleteAllItems();

	if (m_pUserManager == nullptr)
		return;  

	// 获取用户列表
	const auto& users = m_pUserManager->GetUsers();

	// 填充用户到列表
	for (size_t i = 0; i < users.size(); ++i) {
		const UserInfo& user = users[i];

		// 添加用户名
		CString username = CA2T(user.username.c_str(), CP_UTF8);
		int nIndex = m_listUsers.InsertItem(static_cast<int>(i), username);

		// 添加用户类型
		CString userType = CA2T(m_pUserManager->GetUserTypeString(user.userType).c_str(), CP_UTF8);
		m_listUsers.SetItemText(nIndex, 1, userType);

		// 添加角色和密级（从服务器获取）
		if (m_pDACClient) {
			UserRole role;
			SecurityLabel label;
			bool isAdmin;
			if (m_pDACClient->GetUserInfo(user.username, role, label, isAdmin)) {
				CString roleStr = CA2T(DACClient::GetUserRoleDescription(role).c_str(), CP_UTF8);
				m_listUsers.SetItemText(nIndex, 2, roleStr);

				CString labelStr = CA2T(DACClient::GetSecurityLabelDescription(label).c_str(), CP_UTF8);
				m_listUsers.SetItemText(nIndex, 3, labelStr);
			}
			else {
				m_listUsers.SetItemText(nIndex, 2, _T("普通用户"));
				m_listUsers.SetItemText(nIndex, 3, _T("内部"));
			}
		}
		else {
			m_listUsers.SetItemText(nIndex, 2, _T("普通用户"));
			m_listUsers.SetItemText(nIndex, 3, _T("内部"));
		}

		// 设置用户索引为列表项数据
		m_listUsers.SetItemData(nIndex, static_cast<DWORD_PTR>(i));
	}
}

std::vector<std::string> CSystemAdminDlg::GetSelectedUsers()
{
	std::vector<std::string> selectedUsers;

	for (int i = 0; i < m_listUsers.GetItemCount(); i++) {
		if (m_listUsers.GetCheck(i)) {
			CString username = m_listUsers.GetItemText(i, 0);
			selectedUsers.push_back(std::string(CT2A(username)));
		}
	}

	return selectedUsers;
}

void CSystemAdminDlg::OnBnClickedBtnRefresh()
{
	UpdateUserList();
	MessageBox(_T("用户列表已刷新！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
}

void CSystemAdminDlg::OnBnClickedBtnSetRole()
{
	if (m_selectedUserIndex == -1) {
		MessageBox(_T("请选择要设置角色的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (m_pDACClient == nullptr) {
		MessageBox(_T("DAC客户端未初始化！"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	// 获取选中用户的用户名
	CString username = m_listUsers.GetItemText(m_selectedUserIndex, 0);
	std::string strUsername = CT2A(username);

	// 显示角色选择对话框
	const TCHAR* roles[] = { _T("普通用户"), _T("系统管理员"), _T("安全管理员") };

	CInputDialog dlg;
	dlg.m_strTitle = _T("设置角色");
	dlg.m_strPrompt = _T("请输入角色编号：\n\n0 - 普通用户\n1 - 系统管理员\n2 - 安全管理员");
	dlg.m_strInput = _T("0");

	if (dlg.DoModal() != IDOK)
		return;

	int roleValue = _ttoi(dlg.m_strInput);
	if (roleValue < 0 || roleValue > 2) {
		MessageBox(_T("无效的角色编号！请输入0-2之间的数字。"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	UserRole newRole = static_cast<UserRole>(roleValue);

	// 确认操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要将用户 \"%s\" 的角色设置为 \"%s\" 吗？"),
		static_cast<LPCTSTR>(username),
		roles[roleValue]);

	if (MessageBox(confirmMsg, _T("确认设置角色"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		if (m_pDACClient->SetUserRole(strUsername, newRole)) {
			// 记录审计日志
			std::string logDetails = "系统管理员设置用户角色: " + strUsername +
				" -> " + DACClient::GetUserRoleDescription(newRole);
			if (m_pUserManager) {
				m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentAdminUsername, logDetails, "127.0.0.1");
			}

			MessageBox(_T("角色设置成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();
		}
		else {
			MessageBox(_T("角色设置失败！请检查网络连接或权限。"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

void CSystemAdminDlg::UpdateButtonVisibility()
{
	BOOL isDacMode = (m_accessMode == AccessMode::DAC);
	BOOL isMacMode = (m_accessMode == AccessMode::MAC);
	BOOL isHybridMode = (m_accessMode == AccessMode::HYBRID);
	m_btnSetRole.ShowWindow((isMacMode || isHybridMode) ? SW_SHOW : SW_HIDE);
	m_btnBatchSetRole.ShowWindow((isMacMode || isHybridMode) ? SW_SHOW : SW_HIDE);
	m_btnPermManager.ShowWindow((isDacMode || isHybridMode) ? SW_SHOW : SW_HIDE);
}

void CSystemAdminDlg::OnBnClickedBtnBatchSetRole()
{
	if (m_pDACClient == nullptr) {
		MessageBox(_T("DAC客户端未初始化！"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	// 获取选中的用户
	std::vector<std::string> selectedUsers = GetSelectedUsers();

	if (selectedUsers.empty()) {
		MessageBox(_T("请选择要设置角色的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 显示角色选择对话框
	const TCHAR* roles[] = { _T("普通用户"), _T("系统管理员"), _T("安全管理员") };

	CInputDialog dlg;
	dlg.m_strTitle = _T("批量设置角色");
	dlg.m_strPrompt.Format(_T("将为选中的 %d 个用户设置角色\n\n请输入角色编号：\n\n0 - 普通用户\n1 - 系统管理员\n2 - 安全管理员"),
		selectedUsers.size());
	dlg.m_strInput = _T("0");

	if (dlg.DoModal() != IDOK)
		return;

	int roleValue = _ttoi(dlg.m_strInput);
	if (roleValue < 0 || roleValue > 2) {
		MessageBox(_T("无效的角色编号！请输入0-2之间的数字。"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	UserRole newRole = static_cast<UserRole>(roleValue);

	// 确认操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要将选中的 %d 个用户的角色设置为 \"%s\" 吗？"),
		selectedUsers.size(),
		roles[roleValue]);

	if (MessageBox(confirmMsg, _T("确认批量设置角色"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		int successCount = 0;
		int failCount = 0;

		for (const auto& username : selectedUsers) {
			if (m_pDACClient->SetUserRole(username, newRole)) {
				// 记录审计日志
				std::string logDetails = "系统管理员批量设置用户角色: " + username +
					" -> " + DACClient::GetUserRoleDescription(newRole);
				if (m_pUserManager) {
					m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentAdminUsername, logDetails, "127.0.0.1");
				}
				successCount++;
			}
			else {
				failCount++;
			}
		}

		// 显示结果
		CString resultMsg;
		resultMsg.Format(_T("批量设置角色完成！\n\n成功：%d 个\n失败：%d 个"), successCount, failCount);
		MessageBox(resultMsg, _T("批量设置结果"), MB_OK | MB_ICONINFORMATION);

		UpdateUserList();
	}
}

void CSystemAdminDlg::OnBnClickedBtnPermManager()
{
	// 创建权限管理对话框
	CFilePermissionManagerDlg dlg;

	// 传递网络管理器
	if (m_pDACClient && m_pDACClient->GetNetworkManager()) {
		dlg.SetNetworkManager(m_pDACClient->GetNetworkManager());
	}
	else {
		MessageBox(_T("网络管理器未初始化！"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	// 显示对话框
	dlg.DoModal();

	// 记录日志
	if (m_pUserManager) {
		std::string logDetails = "系统管理员 " + m_currentAdminUsername + " 打开了文件权限管理界面";
		m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentAdminUsername, logDetails, "127.0.0.1");
	}
}

void CSystemAdminDlg::OnNMClickListUsers(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pNMItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);

	// 获取选中的项
	m_selectedUserIndex = pNMItemActivate->iItem;

	*pResult = 0;
}
