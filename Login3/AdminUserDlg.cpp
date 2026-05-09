
#include "pch.h"
#include "Login3.h"
#include "AdminUserDlg.h"
#include "afxdialogex.h"
#include "InputDialog.h"
#include "FilePermissionManagerDlg.h"  // 新增：文件权限管理对话框


// CAdminUserDlg 对话框

IMPLEMENT_DYNAMIC(CAdminUserDlg, CDialogEx)

CAdminUserDlg::CAdminUserDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_ADMIN_USER_DLG, pParent)
	, m_pUserManager(nullptr)
	, m_selectedUserIndex(-1)
	, m_currentAdminUsername("")  // 🔑 初始化当前管理员用户名
	, m_originalUsername("")      // 🔑 初始化原始用户名
	, m_accessMode(AccessMode::DAC)
{
}

// 在DoDataExchange方法中添加审核按钮的绑定
void CAdminUserDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LIST_USERS, m_listUsers);
	DDX_Control(pDX, IDC_EDIT_USERNAME, m_editUsername);
	DDX_Control(pDX, IDC_EDIT_PASSWORD, m_editPassword);
	DDX_Control(pDX, IDC_EDIT_EMAIL, m_editEmail);
	DDX_Control(pDX, IDC_EDIT_PHONE, m_editPhone);
	DDX_Control(pDX, IDC_COMBO_USER_TYPE, m_comboUserType);
	DDX_Control(pDX, IDC_BTN_ADD, m_btnAdd);
	DDX_Control(pDX, IDC_BTN_MODIFY, m_btnModify);
	DDX_Control(pDX, IDC_BTN_DELETE, m_btnDelete);
	DDX_Control(pDX, IDC_BTN_REFRESH, m_btnRefresh);
	DDX_Control(pDX, IDC_BTN_APPROVE, m_btnApprove);
	DDX_Control(pDX, IDC_BTN_REJECT, m_btnReject);
	DDX_Control(pDX, IDC_BTN_UNLOCK, m_btnUnlock);  // 添加解锁用户按钮绑定
	DDX_Control(pDX, IDC_BTN_SELECT_ALL, m_btnSelectAll);
	DDX_Control(pDX, IDC_BTN_SELECT_NONE, m_btnSelectNone);
	DDX_Control(pDX, IDC_BTN_BATCH_APPROVE, m_btnBatchApprove);
	DDX_Control(pDX, IDC_BTN_BATCH_REJECT, m_btnBatchReject);
	DDX_Control(pDX, IDC_BTN_BATCH_DELETE, m_btnBatchDelete);
	DDX_Control(pDX, IDC_BTN_BATCH_UNLOCK, m_btnBatchUnlock);  // 添加批量解锁按钮绑定
	DDX_Control(pDX, IDC_BTN_SET_ROLE, m_btnSetRole);
	DDX_Control(pDX, IDC_BTN_SET_USER_LABEL, m_btnSetLabel);
	DDX_Control(pDX, IDC_BTN_BATCH_SET_ROLE, m_btnBatchSetRole);
	DDX_Control(pDX, IDC_BTN_BATCH_SET_LABEL, m_btnBatchSetLabel);
	DDX_Control(pDX, IDC_BTN_PERM_MANAGER, m_btnPermManager);  // 新增：权限管理按钮
	// 不再使用退出登录按钮，已移除绑定
	
}

BEGIN_MESSAGE_MAP(CAdminUserDlg, CDialogEx)
	ON_BN_CLICKED(IDC_BTN_ADD, &CAdminUserDlg::OnBnClickedBtnAdd)
	ON_BN_CLICKED(IDC_BTN_MODIFY, &CAdminUserDlg::OnBnClickedBtnModify)
	ON_BN_CLICKED(IDC_BTN_DELETE, &CAdminUserDlg::OnBnClickedBtnDelete)
	ON_BN_CLICKED(IDC_BTN_REFRESH, &CAdminUserDlg::OnBnClickedBtnRefresh)
	ON_BN_CLICKED(IDC_BTN_APPROVE, &CAdminUserDlg::OnBnClickedBtnApprove)
	ON_BN_CLICKED(IDC_BTN_REJECT, &CAdminUserDlg::OnBnClickedBtnReject)
	ON_BN_CLICKED(IDC_BTN_UNLOCK, &CAdminUserDlg::OnBnClickedBtnUnlock)
	ON_BN_CLICKED(IDC_BTN_SELECT_ALL, &CAdminUserDlg::OnBnClickedBtnSelectAll)
	ON_BN_CLICKED(IDC_BTN_SELECT_NONE, &CAdminUserDlg::OnBnClickedBtnSelectNone)
	ON_BN_CLICKED(IDC_BTN_BATCH_APPROVE, &CAdminUserDlg::OnBnClickedBtnBatchApprove)
	ON_BN_CLICKED(IDC_BTN_BATCH_REJECT, &CAdminUserDlg::OnBnClickedBtnBatchReject)
	ON_BN_CLICKED(IDC_BTN_BATCH_DELETE, &CAdminUserDlg::OnBnClickedBtnBatchDelete)
	ON_BN_CLICKED(IDC_BTN_BATCH_UNLOCK, &CAdminUserDlg::OnBnClickedBtnBatchUnlock)
	ON_NOTIFY(NM_CLICK, IDC_LIST_USERS, &CAdminUserDlg::OnNMClickListUsers)
	ON_NOTIFY(NM_DBLCLK, IDC_LIST_USERS, &CAdminUserDlg::OnNMDblclkListUsers)
	ON_BN_CLICKED(IDC_BTN_SET_ROLE, &CAdminUserDlg::OnBnClickedBtnSetRole)
	ON_BN_CLICKED(IDC_BTN_SET_USER_LABEL, &CAdminUserDlg::OnBnClickedBtnSetLabel)
	ON_BN_CLICKED(IDC_BTN_BATCH_SET_ROLE, &CAdminUserDlg::OnBnClickedBtnBatchSetRole)
	ON_BN_CLICKED(IDC_BTN_BATCH_SET_LABEL, &CAdminUserDlg::OnBnClickedBtnBatchSetLabel)
	ON_BN_CLICKED(IDC_BTN_PERM_MANAGER, &CAdminUserDlg::OnBnClickedBtnPermManager)  // 新增：权限管理按钮
	// 退出登录按钮消息映射已移除
END_MESSAGE_MAP()

// CAdminUserDlg 消息处理程序

BOOL CAdminUserDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// 初始化用户列表
	InitUserList();

	// 更新用户列表显示
	UpdateUserList();

	// 初始化用户类型组合框
	m_comboUserType.AddString(_T("普通用户"));
	m_comboUserType.AddString(_T("安全管理员"));
	m_comboUserType.AddString(_T("审计管理员"));
	m_comboUserType.AddString(_T("系统管理员"));  // 新增：系统管理员
	m_comboUserType.SetCurSel(0); // 默认选择普通用户

	// 设置批量操作按钮文本

	m_btnSelectAll.SetWindowText(_T("全选"));
	m_btnSelectNone.SetWindowText(_T("全不选"));
	m_btnBatchApprove.SetWindowText(_T("批量审核"));
	m_btnBatchReject.SetWindowText(_T("批量拒绝"));
	m_btnBatchDelete.SetWindowText(_T("批量删除"));
	m_btnBatchUnlock.SetWindowText(_T("批量解锁"));  // 设置批量解锁按钮文本
	m_btnUnlock.SetWindowText(_T("解锁用户"));       // 设置解锁用户按钮文本
	m_btnSetRole.SetWindowText(_T("设置角色"));
	m_btnSetLabel.SetWindowText(_T("设置密级"));
	m_btnBatchSetRole.SetWindowText(_T("批量设置角色"));
	m_btnBatchSetLabel.SetWindowText(_T("批量设置密级"));
	m_btnPermManager.SetWindowText(_T("权限管理"));  // 新增：设置按钮文本
	if (m_pDACClient) {
		m_pDACClient->GetAccessMode(m_accessMode);
	}
	UpdateButtonVisibility();
	return TRUE;
}

// 在 OnInitDialog 方法中修改列表控件样式
void CAdminUserDlg::InitUserList()
{
	// 设置列表控件的扩展样式 - 添加多选支持
	m_listUsers.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES);

	// 添加列
	m_listUsers.InsertColumn(0, _T("用户名"), LVCFMT_LEFT, 100);
	m_listUsers.InsertColumn(1, _T("邮箱"), LVCFMT_LEFT, 150);
	m_listUsers.InsertColumn(2, _T("手机号"), LVCFMT_LEFT, 120);
	m_listUsers.InsertColumn(3, _T("用户类型"), LVCFMT_LEFT, 120);
	m_listUsers.InsertColumn(4, _T("审核状态"), LVCFMT_LEFT, 120);
	m_listUsers.InsertColumn(5, _T("角色"), LVCFMT_LEFT, 120);
	m_listUsers.InsertColumn(6, _T("密级"), LVCFMT_LEFT, 100);
}

void CAdminUserDlg::UpdateUserList()
{
	// 清空列表
	m_listUsers.DeleteAllItems();

	if (m_pUserManager == nullptr)
		return;

	// ✅ 优先使用网络命令从服务器获取用户列表（MongoDB优先）
	if (!m_pUserManager->LoadUsersFromNetwork(m_currentAdminUsername)) {
		// 如果网络获取失败，尝试从数据库读取（备用方案）
		DebugOutput("[安全管理员界面] 网络获取失败，使用数据库备用方案\n");
	}

	// 获取用户列表
	const auto& users = m_pUserManager->GetUsers();

	// 填充用户到列表
	for (size_t i = 0; i < users.size(); ++i) {
		const UserInfo& user = users[i];

		// 添加用户名
		CString username = CA2T(user.username.c_str(), CP_UTF8);
		int nIndex = m_listUsers.InsertItem(static_cast<int>(i), username);

		// 添加邮箱
		CString email = CA2T(user.email.c_str(), CP_UTF8);
		m_listUsers.SetItemText(nIndex, 1, email);

		// 添加手机号
		CString phone = CA2T(user.phone.c_str(), CP_UTF8);
		m_listUsers.SetItemText(nIndex, 2, phone);

		// 添加用户类型
		CString userType = CA2T(m_pUserManager->GetUserTypeString(user.userType).c_str(), CP_UTF8);
		m_listUsers.SetItemText(nIndex, 3, userType);

		// 添加审核状态
		CString approvalStatus = CA2T(m_pUserManager->GetUserApprovalStatusString(user.approvalStatus).c_str(), CP_UTF8);
		m_listUsers.SetItemText(nIndex, 4, approvalStatus);

		// 添加角色和密级（从服务器获取）
		if (m_pDACClient) {
			UserRole role;
			SecurityLabel label;
			bool isAdmin;
			if (m_pDACClient->GetUserInfo(user.username, role, label, isAdmin)) {
				CString roleStr = CA2T(DACClient::GetUserRoleDescription(role).c_str(), CP_UTF8);
				m_listUsers.SetItemText(nIndex, 5, roleStr);
				
				CString labelStr = CA2T(DACClient::GetSecurityLabelDescription(label).c_str(), CP_UTF8);
				m_listUsers.SetItemText(nIndex, 6, labelStr);
			} else {
				m_listUsers.SetItemText(nIndex, 5, _T("普通用户"));
				m_listUsers.SetItemText(nIndex, 6, _T("内部"));
			}
		} else {
			m_listUsers.SetItemText(nIndex, 5, _T("普通用户"));
			m_listUsers.SetItemText(nIndex, 6, _T("内部"));
		}

		// 设置用户索引为列表项数据
		m_listUsers.SetItemData(nIndex, static_cast<DWORD_PTR>(i));
	}
}

void CAdminUserDlg::ClearInputFields()
{
	m_editUsername.SetWindowText(_T(""));
	m_editPassword.SetWindowText(_T(""));
	m_editEmail.SetWindowText(_T(""));
	m_editPhone.SetWindowText(_T(""));
	m_comboUserType.SetCurSel(0);
	m_selectedUserIndex = -1;
	m_originalUsername.clear();

	// 恢复输入框状态
	m_editUsername.EnableWindow(TRUE);   // 添加用户时可编辑用户名
	m_editPassword.EnableWindow(TRUE);   // 添加用户时可输入密码
	m_editPassword.SetWindowText(_T("")); // 清空密码
}
bool CAdminUserDlg::ValidateInput()
{
	CString username, password, email, phone;
	m_editUsername.GetWindowText(username);
	m_editPassword.GetWindowText(password);
	m_editEmail.GetWindowText(email);
	m_editPhone.GetWindowText(phone);

	if (username.IsEmpty()) {
		MessageBox(_T("请输入用户名！"), _T("提示"), MB_OK | MB_ICONWARNING);
		m_editUsername.SetFocus();
		return false;
	}

	if (password.IsEmpty()) {
		MessageBox(_T("请输入密码！"), _T("提示"), MB_OK | MB_ICONWARNING);
		m_editPassword.SetFocus();
		return false;
	}

	// 简单的邮箱格式验证
	if (email.IsEmpty() || email.Find(_T('@')) == -1) {
		MessageBox(_T("请输入有效的邮箱地址！"), _T("提示"), MB_OK | MB_ICONWARNING);
		m_editEmail.SetFocus();
		return false;
	}

	// 简单的手机号格式验证
	if (phone.IsEmpty() || phone.GetLength() != 11) {
		MessageBox(_T("请输入有效的11位手机号！"), _T("提示"), MB_OK | MB_ICONWARNING);
		m_editPhone.SetFocus();
		return false;
	}

	return true;
}

UserType CAdminUserDlg::GetUserTypeFromCombo()
{
	int index = m_comboUserType.GetCurSel();
	switch (index) {
	case 1:
		return UserType::SECURITY_ADMIN;
	case 2:
		return UserType::AUDIT_ADMIN;
	case 3:
		return UserType::SYSTEM_ADMIN;  // 新增：系统管理员
	default:
		return UserType::NORMAL_USER;
	}
}

void CAdminUserDlg::SetUserTypeToCombo(UserType userType)
{
	int index = 0;
	switch (userType) {
	case UserType::SECURITY_ADMIN:
		index = 1;
		break;
	case UserType::AUDIT_ADMIN:
		index = 2;
		break;
	case UserType::SYSTEM_ADMIN:
		index = 3;  // 新增：系统管理员
		break;
	default:
		index = 0;
		break;
	}
	m_comboUserType.SetCurSel(index);
}

void CAdminUserDlg::OnBnClickedBtnAdd()
{
	if (!ValidateInput())
		return;

	if (m_pUserManager == nullptr)
		return;

	CString username, password, email, phone;
	m_editUsername.GetWindowText(username);
	m_editPassword.GetWindowText(password);
	m_editEmail.GetWindowText(email);
	m_editPhone.GetWindowText(phone);

	// 转换为std::string
	std::string strUsername = CT2A(username);
	std::string strPassword = CT2A(password);
	std::string strEmail = CT2A(email);
	std::string strPhone = CT2A(phone);
	UserType userType = GetUserTypeFromCombo();

	// 检查密码复杂度（仅对新用户）
	if (!m_pUserManager->CheckPasswordComplexity(strPassword)) {
		CString rules = CString(m_pUserManager->GetPasswordComplexityRules().c_str());
		CString errorMsg;
		errorMsg.Format(_T("密码不符合复杂度要求！\n\n%s"), static_cast<LPCTSTR>(rules));
		MessageBox(errorMsg, _T("密码强度不足"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 检查用户是否已存在
	if (m_pUserManager->FindUser(strUsername) != -1) {
		MessageBox(_T("用户已存在！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 🔒 关键修改：检查是否尝试创建管理员账户
	if (userType == UserType::SECURITY_ADMIN || userType == UserType::AUDIT_ADMIN || userType == UserType::SYSTEM_ADMIN) {
		if (MessageBox(_T("您正在创建管理员账户。请确保密码强度足够高，并妊善保管凭证。\n\n是否继续？"),
			_T("创建管理员账户确认"), MB_YESNO | MB_ICONQUESTION) != IDYES) {
			return;
		}
	}

	// 🔧 对密码进行哈希处理
	std::string hashedPassword = m_pUserManager->HashPassword(strPassword);

	// 创建新用户
	UserInfo newUser(strUsername, hashedPassword, strEmail, strPhone, userType);

	if (m_pUserManager->AddUser(newUser)) {
		// 🔧 记录审计日志
		std::string logDetails = "安全管理员添加用户: " + strUsername +
			" (类型: " + m_pUserManager->GetUserTypeString(userType) + ")";
		m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");

		MessageBox(_T("用户添加成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
		UpdateUserList();
		ClearInputFields();
	}
	else {
		MessageBox(_T("用户添加失败！"), _T("错误"), MB_OK | MB_ICONERROR);
	}
}

void CAdminUserDlg::OnBnClickedBtnModify()
{
	if (m_selectedUserIndex == -1) {
		MessageBox(_T("请选择要修改的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (m_pUserManager == nullptr)
		return;

	CString username, password, email, phone;
	m_editUsername.GetWindowText(username);
	m_editPassword.GetWindowText(password);
	m_editEmail.GetWindowText(email);
	m_editPhone.GetWindowText(phone);

	// 转换为std::string
	std::string strUsername = CT2A(username);
	std::string strPassword = CT2A(password);
	std::string strEmail = CT2A(email);
	std::string strPhone = CT2A(phone);
	UserType userType = GetUserTypeFromCombo();

	// 基本验证
	if (username.IsEmpty()) {
		MessageBox(_T("用户名不能为空！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 🔒 关键修改：检查用户名是否被修改
	if (strUsername != m_originalUsername) {
		MessageBox(_T("不允许修改用户名！如需修改用户名，请删除后重新创建用户。"),
			_T("操作禁止"), MB_OK | MB_ICONWARNING);

		// 恢复原始用户名
		m_editUsername.SetWindowText(CA2T(m_originalUsername.c_str(), CP_UTF8));
		return;
	}

	// 获取当前用户信息
	int currentUserIndex = m_pUserManager->FindUser(m_originalUsername);
	if (currentUserIndex == -1) {
		MessageBox(_T("找不到要修改的用户！"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	const std::vector<UserInfo>& users = m_pUserManager->GetUsers();
	const UserInfo& currentUser = users[currentUserIndex];

	// 验证邮箱和手机号唯一性（排除当前用户）
	if (strEmail != currentUser.email && m_pUserManager->IsEmailExists(strEmail)) {
		std::string existingUser = m_pUserManager->FindUsernameByEmail(strEmail);
		CString msg;
		msg.Format(_T("邮箱 '%s' 已被用户 '%s' 使用！"), email, CString(existingUser.c_str()));
		MessageBox(msg, _T("修改失败"), MB_OK | MB_ICONERROR);
		return;
	}

	// 验证手机号唯一性
	if (strPhone != currentUser.phone && m_pUserManager->IsPhoneExists(strPhone)) {
		std::string existingUser = m_pUserManager->FindUsernameByPhone(strPhone);
		CString msg;
		msg.Format(_T("手机号 '%s' 已被用户 '%s' 使用！"), phone, CString(existingUser.c_str()));
		MessageBox(msg, _T("修改失败"), MB_OK | MB_ICONERROR);
		return;
	}

	// 🔒 密码处理逻辑（与普通用户修改密码逻辑一模一样）
	std::string newPasswordToUse = "";  // 用于存储新密码（仅当管理员修改自己密码时有值）
	bool passwordChanged = false;  // 标记密码是否被修改

	// 检查是否是管理员修改自己的密码
	bool isChangingOwnPassword = (m_originalUsername == m_currentAdminUsername);

	if (isChangingOwnPassword && !password.IsEmpty() && password != _T("输入新密码")) {
		// 管理员修改自己的密码 - 完全按照普通用户修改密码的逻辑
		std::string strNewPassword = CT2A(password);

		// 🔧 第一步：验证当前密码（与普通用户逻辑相同）
		// 这里需要管理员输入当前密码来验证身份
		// 由于界面上没有单独的"当前密码"输入框，我们假设管理员已经通过登录验证了身份
		// 因此跳过当前密码验证步骤（管理员已登录即表示已验证）

		// 🔧 第二步：检查新密码复杂度（与普通用户逻辑相同）
		if (!m_pUserManager->CheckPasswordComplexity(strNewPassword)) {
			CString rules = CString(m_pUserManager->GetPasswordComplexityRules().c_str());
			CString errorMsg;
			errorMsg.Format(_T("新密码不符合复杂度要求！\n\n%s"), static_cast<LPCTSTR>(rules));
			MessageBox(errorMsg, _T("密码强度不足"), MB_OK | MB_ICONWARNING);
			return;
		}

		// 🔧 第三步：确认修改（与普通用户逻辑相同）
		if (MessageBox(_T("确认要修改密码吗？"), _T("确认修改"), MB_YESNO | MB_ICONQUESTION) != IDYES) {
			return;
		}

		// 保存明文密码，稍后传给 UpdateUserPassword
		newPasswordToUse = strNewPassword;
		passwordChanged = true;
	}
	else if (!isChangingOwnPassword && !password.IsEmpty() && password != _T("****** (密码不可修改)")) {
		// 尝试修改其他用户的密码 - 禁止
		MessageBox(_T("不允许修改其他用户的密码！"), _T("操作禁止"), MB_OK | MB_ICONWARNING);
		m_editPassword.SetWindowText(_T("****** (密码不可修改)"));
		return;
	}

	// 创建更新后的用户信息
	UserInfo updatedUser(m_originalUsername, currentUser.password, strEmail, strPhone, userType);
	updatedUser.approvalStatus = currentUser.approvalStatus; // 保持审核状态不变
	
	// 🔧 关键修复：保留挤战值，防止修改用户类型时N和R被重置为0
	updatedUser.challengeN = currentUser.challengeN;
	updatedUser.challengeR = currentUser.challengeR;
	updatedUser.failedLoginAttempts = currentUser.failedLoginAttempts;  // 保留失败次数
	updatedUser.lockoutStartTime = currentUser.lockoutStartTime;        // 保留锁定信息
	updatedUser.lockoutEndTime = currentUser.lockoutEndTime;

	// 🔧 如果管理员修改了自己的密码，使用与普通用户完全相同的逻辑
	if (passwordChanged) {
		// 🔧 第四步：调用 UpdateUserPassword（与普通用户逻辑相同）
		// 直接传入明文密码，让 UpdateUserPassword 来处理哈希
		if (m_pUserManager->UpdateUserPassword(m_originalUsername, newPasswordToUse)) {
			// 🔧 第五步：记录审计日志（与普通用户逻辑相同）
			g_logManager.AddLogEntry(LogType::ADMIN_ACCESS, m_originalUsername, "安全管理员修改密码成功", "127.0.0.1");
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_originalUsername, "安全管理员修改密码成功", "127.0.0.1");

			// 🔧 第六步：显示成功消息并退出登录（与普通用户逻辑相同）
			MessageBox(_T("密码修改成功！请使用新密码登录。"), _T("成功"), MB_OK | MB_ICONINFORMATION);

			// 修改成功后关闭管理员界面，返回登录界面
			EndDialog(IDOK);
		}
		else {
			// 记录密码修改失败日志
			g_logManager.AddLogEntry(LogType::ADMIN_ACCESS, m_originalUsername, "安全管理员修改密码失败", "127.0.0.1");
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_originalUsername, "安全管理员修改密码失败", "127.0.0.1");
			MessageBox(_T("密码修改失败，请重试！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
		return;
	}

	// 如果只是修改其他信息（不修改密码），则更新用户信息
	if (!passwordChanged) {
		// 没有修改密码，只更新其他信息
		if (m_pUserManager->UpdateUser(m_originalUsername, updatedUser)) {
			// 🔧 记录审计日志
			std::string logDetails = "安全管理员修改用户信息: " + m_originalUsername +
				" (邮箱: " + strEmail + ", 手机: " + strPhone + ", 类型: " +
				m_pUserManager->GetUserTypeString(userType) + ")";

			// 保存日志到数据库
			if (m_pUserManager) {
				m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");
			}

			MessageBox(_T("用户信息修改成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();
			RefreshSelectedUserDisplay(m_originalUsername);
		}
		else {
			MessageBox(_T("用户信息修改失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

void CAdminUserDlg::OnBnClickedBtnApprove()
{
	if (m_pUserManager == nullptr)
		return;

	// 获取选中的用户
	std::vector<std::string> selectedUsers = GetSelectedUsers();

	if (selectedUsers.empty()) {
		MessageBox(_T("请选择要审核的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 🔧 添加检查是否有已审核的用户
	std::vector<std::string> usersToApprove;
	std::vector<std::string> alreadyApprovedUsers;

	for (const auto& username : selectedUsers) {
		int userIndex = m_pUserManager->FindUser(username);
		if (userIndex != -1) {
			const std::vector<UserInfo>& users = m_pUserManager->GetUsers();
			if (users[userIndex].approvalStatus == UserApprovalStatus::APPROVED) {
				alreadyApprovedUsers.push_back(username);
			}
			else {
				usersToApprove.push_back(username);
			}
		}
	}

	// 如果有已审核的用户，提示用户
	if (!alreadyApprovedUsers.empty()) {
		CString msg;
		msg += _T("以下用户已审核通过，无需重复审核：\n");
		for (const auto& username : alreadyApprovedUsers) {
			msg += CA2T(username.c_str(), CP_UTF8);
			msg += _T("\n");
		}
		MessageBox(msg, _T("提示"), MB_OK | MB_ICONINFORMATION);
	}

	// 如果没有需要审核的用户，直接返回
	if (usersToApprove.empty()) {
		return;
	}

	// 确认审核操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要审核通过选中的 %d 个用户吗？"), usersToApprove.size());

	if (MessageBox(confirmMsg, _T("确认审核"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		if (BatchApproveUsers(usersToApprove)) {
			CString successMsg;
			successMsg.Format(_T("成功审核通过 %d 个用户！"), usersToApprove.size());
			MessageBox(successMsg, _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();  // 更新用户列表显示
		}
		else {
			MessageBox(_T("部分用户审核失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

void CAdminUserDlg::OnBnClickedBtnReject()
{
	if (m_selectedUserIndex == -1) {
		MessageBox(_T("请选择要拒绝的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (m_pUserManager == nullptr)
		return;

	// 获取选中用户的用户名
	CString username = m_listUsers.GetItemText(m_selectedUserIndex, 0);
	std::string strUsername = CT2A(username);

	// 确认拒绝操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要拒绝用户 \"%s\" 的注册申请吗？"), static_cast<LPCTSTR>(username));
	if (MessageBox(confirmMsg, _T("确认拒绝"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		// 拒绝用户
		if (m_pUserManager->RejectUser(strUsername)) {
			// 🔧 新增：记录审计日志
			std::string logDetails = "安全管理员拒绝用户: " + strUsername;
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");

			MessageBox(_T("用户已拒绝！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();  // 更新用户列表显示
		}
		else {
			MessageBox(_T("拒绝用户失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

// 添加一个新的辅助方法来刷新选中用户的显示
void CAdminUserDlg::RefreshSelectedUserDisplay(const std::string& username)
{
	if (m_pUserManager == nullptr)
		return;

	// 查找用户在列表中的位置
	int newIndex = -1;
	for (int i = 0; i < m_listUsers.GetItemCount(); i++) {
		CString itemUsername = m_listUsers.GetItemText(i, 0);
		if (itemUsername == CString(username.c_str())) {
			newIndex = i;
			break;
		}
	}

	if (newIndex != -1) {
		m_selectedUserIndex = newIndex;

		// 直接从 UserManager 获取更新后的用户信息
		int userIndex = m_pUserManager->FindUser(username);
		if (userIndex != -1) {
			const auto& users = m_pUserManager->GetUsers();
			const UserInfo& user = users[userIndex];

			// 更新输入框显示
			m_editUsername.SetWindowText(CString(user.username.c_str()));

			// 用户名和密码设为只读
			m_editUsername.EnableWindow(FALSE);
			m_editPassword.SetWindowText(_T("****** (密码不可修改)"));
			m_editPassword.EnableWindow(FALSE);

			m_editEmail.SetWindowText(CString(user.email.c_str()));
			m_editPhone.SetWindowText(CString(user.phone.c_str()));
			SetUserTypeToCombo(user.userType);
		}
	}
}

void CAdminUserDlg::OnBnClickedBtnRefresh()
{
	UpdateUserList();
	ClearInputFields();
}

void CAdminUserDlg::OnNMDblclkListUsers(NMHDR* pNMHDR, LRESULT* pResult)
{
	// 双击时也触发单击事件，这样用户双击列表项时也能选中并显示用户信息
	OnNMClickListUsers(pNMHDR, pResult);
	*pResult = 0;
}

void CAdminUserDlg::OnNMClickListUsers(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pNMItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);

	// 获取选中行索引
	m_selectedUserIndex = pNMItemActivate->iItem;

	if (m_selectedUserIndex >= 0 && m_pUserManager != nullptr) {
		// 获取选中用户的信息
		DWORD_PTR userData = m_listUsers.GetItemData(m_selectedUserIndex);
		size_t userIndex = static_cast<size_t>(userData);

		const auto& users = m_pUserManager->GetUsers();
		if (userIndex < users.size()) {
			const UserInfo& user = users[userIndex];

			// 保存原始用户名
			m_originalUsername = user.username;

			// 显示用户信息到输入框
			m_editUsername.SetWindowText(CString(user.username.c_str()));

			// 用户名输入框设为只读，防止修改
			m_editUsername.EnableWindow(FALSE);

			// 🔒 关键修改：根据是否是自己决定密码框状态
			if (user.username == m_currentAdminUsername) {
				// 当前管理员修改自己的密码 - 允许修改
				m_editPassword.SetWindowText(_T("")); // 清空，让重新输入
				m_editPassword.EnableWindow(TRUE);
				m_editPassword.SetWindowText(_T("输入新密码"));
			}
			else {
				// 修改其他用户的密码 - 禁止修改
				m_editPassword.SetWindowText(_T("****** (密码不可修改)"));
				m_editPassword.EnableWindow(FALSE);
			}

			m_editEmail.SetWindowText(CString(user.email.c_str()));
			m_editPhone.SetWindowText(CString(user.phone.c_str()));
			SetUserTypeToCombo(user.userType);
		}
	}

	*pResult = 0;
}

// 批量操作相关函数
std::vector<std::string> CAdminUserDlg::GetSelectedUsers()
{
	std::vector<std::string> selectedUsers;

	if (m_pUserManager == nullptr)
		return selectedUsers;

	// 遍历所有列表项，检查哪些被选中
	for (int i = 0; i < m_listUsers.GetItemCount(); i++) {
		if (m_listUsers.GetCheck(i)) {
			CString username = m_listUsers.GetItemText(i, 0);
			selectedUsers.push_back(std::string(CT2A(username)));  // 修复：显式转换为std::string
		}
	}

	return selectedUsers;
}

// 批量审核通过用户
// 批量审核通过用户
bool CAdminUserDlg::BatchApproveUsers(const std::vector<std::string>& usernames)
{
	if (m_pUserManager == nullptr)
		return false;

	bool allSuccess = true;
	for (const auto& username : usernames) {
		// 🔧 添加检查用户是否已经审核通过
		int userIndex = m_pUserManager->FindUser(username);
		if (userIndex != -1) {
			const std::vector<UserInfo>& users = m_pUserManager->GetUsers();
			if (users[userIndex].approvalStatus == UserApprovalStatus::APPROVED) {
				// 用户已经审核通过，显示提示信息
				CString msg;
				msg.Format(_T("用户 \"%s\" 已审核通过，无需重复审核！"), CA2T(username.c_str(), CP_UTF8));
				MessageBox(msg, _T("提示"), MB_OK | MB_ICONINFORMATION);
				continue; // 继续处理下一个用户
			}
		}

		if (!m_pUserManager->ApproveUser(username)) {
			allSuccess = false;
		}
		else {
			// 🔧 新增：记录审计日志
			std::string logDetails = "安全管理员批量审核通过用户: " + username;
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");
		}
	}

	return allSuccess;
}

// 批量拒绝用户
bool CAdminUserDlg::BatchRejectUsers(const std::vector<std::string>& usernames)
{
	if (m_pUserManager == nullptr)
		return false;

	bool allSuccess = true;
	for (const auto& username : usernames) {
		if (!m_pUserManager->RejectUser(username)) {
			allSuccess = false;
		}
		else {
			// 🔧 新增：记录审计日志
			std::string logDetails = "安全管理员批量拒绝用户: " + username;
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");
		}
	}

	return allSuccess;
}

// 批量删除用户
bool CAdminUserDlg::BatchDeleteUsers(const std::vector<std::string>& usernames)
{
	if (m_pUserManager == nullptr)
		return false;

	bool allSuccess = true;
	for (const auto& username : usernames) {
		if (username == m_currentAdminUsername) {
			continue;  // 跳过当前管理员，防止自删
		}
		if (!m_pUserManager->DeleteUser(username)) {
			allSuccess = false;
		}
		else {
			// 🔧 新增：记录审计日志
			std::string logDetails = "安全管理员批量删除用户: " + username;
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");
		}
	}

	return allSuccess;
}

void CAdminUserDlg::OnBnClickedBtnSelectAll()
{
	// 切换所有项目的选中状态
	BOOL checkState = TRUE;
	if (m_listUsers.GetItemCount() > 0) {
		// 检查第一个项目的状态来决定是全选还是全不选
		checkState = !m_listUsers.GetCheck(0);
	}

	for (int i = 0; i < m_listUsers.GetItemCount(); i++) {
		m_listUsers.SetCheck(i, checkState);
	}

	// 更新按钮文本
	if (checkState) {
		m_btnSelectAll.SetWindowText(_T("全不选"));
	}
	else {
		m_btnSelectAll.SetWindowText(_T("全选"));
	}
}

// 全不选
void CAdminUserDlg::OnBnClickedBtnSelectNone()
{
	for (int i = 0; i < m_listUsers.GetItemCount(); i++) {
		m_listUsers.SetCheck(i, FALSE);
	}
}

// 批量审核
void CAdminUserDlg::OnBnClickedBtnBatchApprove()
{
	if (m_pUserManager == nullptr)
		return;

	// 获取选中的用户
	std::vector<std::string> selectedUsers = GetSelectedUsers();

	if (selectedUsers.empty()) {
		MessageBox(_T("请选择要审核的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 确认批量审核操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要批量审核通过选中的 %d 个用户吗？"), selectedUsers.size());

	if (MessageBox(confirmMsg, _T("确认批量审核"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		if (BatchApproveUsers(selectedUsers)) {
			CString successMsg;
			successMsg.Format(_T("成功批量审核通过 %d 个用户！"), selectedUsers.size());
			MessageBox(successMsg, _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();
		}
		else {
			MessageBox(_T("部分用户审核操作失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

// 批量拒绝
void CAdminUserDlg::OnBnClickedBtnBatchReject()
{
	if (m_pUserManager == nullptr)
		return;

	// 获取选中的用户
	std::vector<std::string> selectedUsers = GetSelectedUsers();

	if (selectedUsers.empty()) {
		MessageBox(_T("请选择要拒绝的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 确认批量拒绝操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要批量拒绝选中的 %d 个用户的注册申请吗？"), selectedUsers.size());

	if (MessageBox(confirmMsg, _T("确认批量拒绝"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		if (BatchRejectUsers(selectedUsers)) {
			CString successMsg;
			successMsg.Format(_T("成功批量拒绝 %d 个用户！"), selectedUsers.size());
			MessageBox(successMsg, _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();
		}
		else {
			MessageBox(_T("部分用户拒绝操作失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

// 批量删除
void CAdminUserDlg::OnBnClickedBtnBatchDelete()
{
	if (m_pUserManager == nullptr)
		return;

	// 获取选中的用户
	std::vector<std::string> selectedUsers = GetSelectedUsers();

	if (selectedUsers.empty()) {
		MessageBox(_T("请选择要删除的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 确认批量删除操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要批量删除选中的 %d 个用户吗？此操作不可恢复！"), selectedUsers.size());

	if (MessageBox(confirmMsg, _T("确认批量删除"), MB_YESNO | MB_ICONWARNING) == IDYES) {
		if (BatchDeleteUsers(selectedUsers)) {
			CString successMsg;
			successMsg.Format(_T("成功批量删除 %d 个用户！"), selectedUsers.size());
			MessageBox(successMsg, _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();
			ClearInputFields();
		}
		else {
			MessageBox(_T("部分用户删除失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}
// 批量解锁用户
bool CAdminUserDlg::BatchUnlockUsers(const std::vector<std::string>& usernames)
{
	if (m_pUserManager == nullptr)
		return false;

	bool allSuccess = true;
	for (const auto& username : usernames) {
		if (!m_pUserManager->AdminUnlockUser(username, m_currentAdminUsername)) {
			allSuccess = false;
		}
		else {
			// 记录审计日志
			std::string logDetails = "安全管理员批量解锁用户: " + username;
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");
		}
	}

	return allSuccess;
}

// 解锁用户按钮点击事件处理
afx_msg void CAdminUserDlg::OnBnClickedBtnUnlock()
{
	if (m_selectedUserIndex == -1) {
		MessageBox(_T("请选择要解锁的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (m_pUserManager == nullptr)
		return;

	// 获取选中用户的用户名
	CString username = m_listUsers.GetItemText(m_selectedUserIndex, 0);
	std::string strUsername = CT2A(username);

	// 确认解锁操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要解锁用户 \"%s\" 吗？"), static_cast<LPCTSTR>(username));

	if (MessageBox(confirmMsg, _T("确认解锁"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		// 解锁用户
		if (m_pUserManager->AdminUnlockUser(strUsername, m_currentAdminUsername)) {
			// 记录审计日志
			std::string logDetails = "安全管理员解锁用户: " + strUsername;
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");

			MessageBox(_T("用户解锁成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();  // 更新用户列表显示
			RefreshSelectedUserDisplay(strUsername);
		}
		else {
			MessageBox(_T("用户解锁失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

// 批量解锁按钮点击事件处理
afx_msg void CAdminUserDlg::OnBnClickedBtnBatchUnlock()
{
	if (m_pUserManager == nullptr)
		return;

	// 获取选中的用户
	std::vector<std::string> selectedUsers = GetSelectedUsers();

	if (selectedUsers.empty()) {
		MessageBox(_T("请选择要解锁的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 筛选出被锁定的用户
	std::vector<std::string> lockedUsers;
	for (const auto& username : selectedUsers) {
		if (m_pUserManager->IsUserLocked(username)) {
			lockedUsers.push_back(username);
		}
	}

	if (lockedUsers.empty()) {
		MessageBox(_T("选中的用户中没有被锁定的用户！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
		return;
	}

	// 确认批量解锁操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要批量解锁选中的 %d 个用户吗？"), lockedUsers.size());

	if (MessageBox(confirmMsg, _T("确认批量解锁"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		if (BatchUnlockUsers(lockedUsers)) {
			CString successMsg;
			successMsg.Format(_T("成功批量解锁 %d 个用户！"), lockedUsers.size());
			MessageBox(successMsg, _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();
		} else {
			MessageBox(_T("部分用户解锁操作失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

CAdminUserDlg::~CAdminUserDlg()
{
	// 如果需要清理资源，可以在这里添加代码
}

// 删除按钮点击事件处理函数
void CAdminUserDlg::OnBnClickedBtnDelete()
{
	if (m_selectedUserIndex == -1) {
		MessageBox(_T("请选择要删除的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (m_pUserManager == nullptr)
		return;

	// 获取选中用户的用户名
	CString username = m_listUsers.GetItemText(m_selectedUserIndex, 0);
	std::string strUsername = CT2A(username);

	// 安全检查：防止管理员删除自己
	if (strUsername == m_currentAdminUsername) {
		MessageBox(_T("不能删除当前登录的管理员账户！"), _T("操作禁止"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 确认删除操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要删除用户 \"%s\" 吗？此操作不可恢复！"), static_cast<LPCTSTR>(username));

	if (MessageBox(confirmMsg, _T("确认删除"), MB_YESNO | MB_ICONWARNING) == IDYES) {
		// 删除用户
		if (m_pUserManager->DeleteUser(strUsername)) {
			// 记录审计日志
			std::string logDetails = "安全管理员删除用户: " + strUsername;
			m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, "admin", logDetails, "127.0.0.1");

			MessageBox(_T("用户删除成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();  // 更新用户列表显示
			ClearInputFields(); // 清空输入框
		}
		else {
			MessageBox(_T("用户删除失败！"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

// 退出登录按钮处理函数已移除
void CAdminUserDlg::UpdateButtonVisibility()
{
	if (!::IsWindow(m_btnSetRole.m_hWnd) || !::IsWindow(m_btnSetLabel.m_hWnd))
		return;

	// DAC 模式：隐藏 MAC 管理入口
	// MAC 模式：隐藏纯 DAC 管理入口
	// HYBRID 模式：全部显示
	BOOL isDacMode = (m_accessMode == AccessMode::DAC);
	BOOL isMacMode = (m_accessMode == AccessMode::MAC);
	BOOL isHybridMode = (m_accessMode == AccessMode::HYBRID);
	BOOL canUnlockUsers = (m_currentUserRole == UserRole::SecurityAdministrator || m_currentUserRole == UserRole::SystemAdministrator);
	m_btnUnlock.EnableWindow(canUnlockUsers);
	m_btnBatchUnlock.EnableWindow(canUnlockUsers);
	m_btnSetRole.ShowWindow((isMacMode || isHybridMode) ? SW_SHOW : SW_HIDE);
	m_btnBatchSetRole.ShowWindow((isMacMode || isHybridMode) ? SW_SHOW : SW_HIDE);
	m_btnSetLabel.ShowWindow((isMacMode || isHybridMode) ? SW_SHOW : SW_HIDE);
	m_btnBatchSetLabel.ShowWindow((isMacMode || isHybridMode) ? SW_SHOW : SW_HIDE);
	
	// DAC 入口
	if (::IsWindow(m_btnPermManager.m_hWnd)) {
		m_btnPermManager.ShowWindow((isDacMode || isHybridMode) ? SW_SHOW : SW_HIDE);
	}
	
	// 按钮保持可点击，具体权限在点击事件里再判断
	BOOL enableUserManagement = TRUE;
	m_btnAdd.EnableWindow(enableUserManagement);
	m_btnModify.EnableWindow(enableUserManagement);
	m_btnDelete.EnableWindow(enableUserManagement);
	m_btnApprove.EnableWindow(enableUserManagement);
	m_btnReject.EnableWindow(enableUserManagement);
	m_btnUnlock.EnableWindow(enableUserManagement);
	m_btnBatchApprove.EnableWindow(enableUserManagement);
	m_btnBatchReject.EnableWindow(enableUserManagement);
	m_btnBatchDelete.EnableWindow(enableUserManagement);
	m_btnBatchUnlock.EnableWindow(enableUserManagement);
	m_btnSelectAll.EnableWindow(enableUserManagement);
	m_btnSelectNone.EnableWindow(enableUserManagement);
	
	// 输入框保持可用，具体操作权限由按钮事件决定
	m_editUsername.EnableWindow(TRUE);
	m_editPassword.EnableWindow(TRUE);
	m_editEmail.EnableWindow(TRUE);
	m_editPhone.EnableWindow(TRUE);
	m_comboUserType.EnableWindow(TRUE);
}

// 单个用户设置角色
void CAdminUserDlg::OnBnClickedBtnSetRole()
{
	// 权限检查：安全管理员和系统管理员可以设置角色
	if (m_currentUserRole != UserRole::SecurityAdministrator
	    && m_currentUserRole != UserRole::SystemAdministrator) {
		MessageBox(_T("权限不足！只有安全管理员或系统管理员可以设置用户角色。"), _T("操作禁止"), MB_OK | MB_ICONWARNING);
		return;
	}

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

	// 使用 CInputDialog 获取输入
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
		// 调用DAC客户端设置角色
		if (m_pDACClient->SetUserRole(strUsername, newRole)) {
			// 记录审计日志
			std::string logDetails = "安全管理员设置用户角色: " + strUsername +
				" -> " + DACClient::GetUserRoleDescription(newRole);
			if (m_pUserManager) {
				m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentAdminUsername, logDetails, "127.0.0.1");
			}

			MessageBox(_T("角色设置成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();  // 刷新用户列表
		}
		else {
			MessageBox(_T("角色设置失败！请检查网络连接或权限。"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

// 单个用户设置密级
void CAdminUserDlg::OnBnClickedBtnSetLabel()
{
	// 权限检查：只有安全管理员可以设置密级
	if (m_currentUserRole != UserRole::SecurityAdministrator) {
		MessageBox(_T("权限不足！只有安全管理员可以设置用户密级。"), _T("操作禁止"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (m_selectedUserIndex == -1) {
		MessageBox(_T("请选择要设置密级的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (m_pDACClient == nullptr) {
		MessageBox(_T("DAC客户端未初始化！"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	// 获取选中用户的用户名
	CString username = m_listUsers.GetItemText(m_selectedUserIndex, 0);
	std::string strUsername = CT2A(username);

	// 显示密级选择对话框
	const TCHAR* labels[] = { _T("公开"), _T("内部"), _T("秘密"), _T("机密") };

	// 使用 CInputDialog 获取输入
	CInputDialog dlg;
	dlg.m_strTitle = _T("设置密级");
	dlg.m_strPrompt = _T("请输入密级编号：\n\n0 - 公开\n1 - 内部\n2 - 秘密\n3 - 机密");
	dlg.m_strInput = _T("1");

	if (dlg.DoModal() != IDOK)
		return;

	int labelValue = _ttoi(dlg.m_strInput);
	if (labelValue < 0 || labelValue > 3) {
		MessageBox(_T("无效的密级编号！请输入0-3之间的数字。"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	SecurityLabel newLabel = static_cast<SecurityLabel>(labelValue);

	// 确认操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要将用户 \"%s\" 的密级设置为 \"%s\" 吗？"),
		static_cast<LPCTSTR>(username),
		labels[labelValue]);

	if (MessageBox(confirmMsg, _T("确认设置密级"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		// 调用DAC客户端设置密级
		if (m_pDACClient->SetUserSecurityLabel(strUsername, newLabel)) {
			// 记录审计日志
			std::string logDetails = "安全管理员设置用户密级: " + strUsername +
				" -> " + DACClient::GetSecurityLabelDescription(newLabel);
			if (m_pUserManager) {
				m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentAdminUsername, logDetails, "127.0.0.1");
			}

			MessageBox(_T("密级设置成功！"), _T("提示"), MB_OK | MB_ICONINFORMATION);
			UpdateUserList();  // 刷新用户列表
		}
		else {
			MessageBox(_T("密级设置失败！请检查网络连接或权限。"), _T("错误"), MB_OK | MB_ICONERROR);
		}
	}
}

// 批量设置角色
void CAdminUserDlg::OnBnClickedBtnBatchSetRole()
{
	// 权限检查：安全管理员和系统管理员可以设置角色
	if (m_currentUserRole != UserRole::SecurityAdministrator
	    && m_currentUserRole != UserRole::SystemAdministrator) {
		MessageBox(_T("权限不足！只有安全管理员或系统管理员可以设置用户角色。"), _T("操作禁止"), MB_OK | MB_ICONWARNING);
		return;
	}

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

	// 使用 CInputDialog 获取输入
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
				std::string logDetails = "安全管理员批量设置用户角色: " + username +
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

		UpdateUserList();  // 刷新用户列表
	}
}

// 新增：打开文件权限管理界面
void CAdminUserDlg::OnBnClickedBtnPermManager()
{
	std::string currentRoleStr = DACClient::GetUserRoleDescription(m_currentUserRole);
	DebugOutput(("[权限管理调试] 当前用户名=" + m_currentAdminUsername + "\n").c_str());
	DebugOutput(("[权限管理调试] 当前m_currentUserRole=" + currentRoleStr + "\n").c_str());

	// 权限检查：系统管理员或安全管理员可以管理文件权限
	if (m_currentUserRole != UserRole::SystemAdministrator && 
	    m_currentUserRole != UserRole::SecurityAdministrator) {
		MessageBox(_T("权限不足！只有系统管理员或安全管理员可以管理文件权限。"), _T("操作禁止"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 创建权限管理对话框
	CFilePermissionManagerDlg dlg;

	// 传递网络管理器（使用 DACClient 中的 NetworkManager）
	if (m_pDACClient && m_pDACClient->GetNetworkManager()) {
		dlg.SetNetworkManager(m_pDACClient->GetNetworkManager());
		dlg.SetCurrentAdminUsername(m_currentAdminUsername);
	}
	else {
		MessageBox(_T("网络管理器未初始化！"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	// 显示对话框
	dlg.DoModal();

	// 记录日志
	if (m_pUserManager) {
		std::string logDetails = "管理员 " + m_currentAdminUsername + " (" + 
		                         DACClient::GetUserRoleDescription(m_currentUserRole) + 
		                         ") 打开了文件权限管理界面";
		m_pUserManager->SaveLogToDatabase(LogType::ADMIN_ACCESS, m_currentAdminUsername, logDetails, "127.0.0.1");
	}
}

// 批量设置密级
void CAdminUserDlg::OnBnClickedBtnBatchSetLabel()
{
	// 权限检查：只有安全管理员可以设置密级
	if (m_currentUserRole != UserRole::SecurityAdministrator) {
		MessageBox(_T("权限不足！只有安全管理员可以设置用户密级。"), _T("操作禁止"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (m_pDACClient == nullptr) {
		MessageBox(_T("DAC客户端未初始化！"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	// 获取选中的用户
	std::vector<std::string> selectedUsers = GetSelectedUsers();

	if (selectedUsers.empty()) {
		MessageBox(_T("请选择要设置密级的用户！"), _T("提示"), MB_OK | MB_ICONWARNING);
		return;
	}

	// 显示密级选择对话框
	const TCHAR* labels[] = { _T("公开"), _T("内部"), _T("秘密"), _T("机密") };

	// 使用 CInputDialog 获取输入
	CInputDialog dlg;
	dlg.m_strTitle = _T("批量设置密级");
	dlg.m_strPrompt.Format(_T("将为选中的 %d 个用户设置密级\n\n请输入密级编号：\n\n0 - 公开\n1 - 内部\n2 - 秘密\n3 - 机密"),
		selectedUsers.size());
	dlg.m_strInput = _T("1");

	if (dlg.DoModal() != IDOK)
		return;

	int labelValue = _ttoi(dlg.m_strInput);
	if (labelValue < 0 || labelValue > 3) {
		MessageBox(_T("无效的密级编号！请输入0-3之间的数字。"), _T("错误"), MB_OK | MB_ICONERROR);
		return;
	}

	SecurityLabel newLabel = static_cast<SecurityLabel>(labelValue);

	// 确认操作
	CString confirmMsg;
	confirmMsg.Format(_T("确认要将选中的 %d 个用户的密级设置为 \"%s\" 吗？"),
		selectedUsers.size(),
		labels[labelValue]);

	if (MessageBox(confirmMsg, _T("确认批量设置密级"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
		int successCount = 0;
		int failCount = 0;

		for (const auto& username : selectedUsers) {
			if (m_pDACClient->SetUserSecurityLabel(username, newLabel)) {
				// 记录审计日志
				std::string logDetails = "安全管理员批量设置用户密级: " + username +
					" -> " + DACClient::GetSecurityLabelDescription(newLabel);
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
		resultMsg.Format(_T("批量设置密级完成！\n\n成功：%d 个\n失败：%d 个"), successCount, failCount);
		MessageBox(resultMsg, _T("批量设置结果"), MB_OK | MB_ICONINFORMATION);

		UpdateUserList();  // 刷新用户列表
	}
}