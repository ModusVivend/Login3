#include "pch.h"
#include "Login3.h"
#include "FilePermissionManagerDlg.h"
#include "afxdialogex.h"
#include <sstream>

IMPLEMENT_DYNAMIC(CFilePermissionManagerDlg, CDialogEx)

CFilePermissionManagerDlg::CFilePermissionManagerDlg(CWnd* pParent /*=nullptr*/)
    : CDialogEx(IDD_FILE_PERMISSION_MANAGER, pParent)
    , m_pNetworkManager(nullptr)
{
}

CFilePermissionManagerDlg::~CFilePermissionManagerDlg()
{
}

void CFilePermissionManagerDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST_PERMISSIONS, m_listPermissions);
    DDX_Control(pDX, IDC_EDIT_USERNAME_PERM, m_editUsername);
    DDX_Control(pDX, IDC_EDIT_FILENAME_PERM, m_editFileName);
    DDX_Control(pDX, IDC_EDIT_PERMISSION, m_editPermission);
    DDX_Control(pDX, IDC_BTN_ADD_PERM, m_btnAdd);
    DDX_Control(pDX, IDC_BTN_DELETE_PERM, m_btnDelete);
    DDX_Control(pDX, IDC_BTN_REFRESH_PERM, m_btnRefresh);
    DDX_Control(pDX, IDC_BTN_GRANT_CAPABILITY, m_btnGrantCapability);
}

BEGIN_MESSAGE_MAP(CFilePermissionManagerDlg, CDialogEx)
    ON_BN_CLICKED(IDC_BTN_ADD_PERM, &CFilePermissionManagerDlg::OnBnClickedBtnAdd)
    ON_BN_CLICKED(IDC_BTN_DELETE_PERM, &CFilePermissionManagerDlg::OnBnClickedBtnDelete)
    ON_BN_CLICKED(IDC_BTN_REFRESH_PERM, &CFilePermissionManagerDlg::OnBnClickedBtnRefresh)
    ON_BN_CLICKED(IDC_BTN_GRANT_CAPABILITY, &CFilePermissionManagerDlg::OnBnClickedBtnGrantCapability)
    ON_NOTIFY(NM_CLICK, IDC_LIST_PERMISSIONS, &CFilePermissionManagerDlg::OnNMClickListPermissions)
END_MESSAGE_MAP()

BOOL CFilePermissionManagerDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    // 初始化权限列表
    InitPermissionList();

    m_btnAdd.SetWindowText(_T("授权"));
    m_btnDelete.SetWindowText(_T("撤销"));
    m_btnRefresh.SetWindowText(_T("刷新"));
    m_btnGrantCapability.SetWindowText(_T("签发Capability"));
    SetWindowText(_T("权限管理 - Capability/ACL"));

    // 加载所有权限数据
    LoadAllPermissions();

    return TRUE;
}

void CFilePermissionManagerDlg::InitPermissionList()
{
    // 设置列表样式
    m_listPermissions.SetExtendedStyle(
        LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES
    );

    // 添加列
    m_listPermissions.InsertColumn(0, _T("用户名"), LVCFMT_LEFT, 150);
    m_listPermissions.InsertColumn(1, _T("文件名"), LVCFMT_LEFT, 200);
    m_listPermissions.InsertColumn(2, _T("权限"), LVCFMT_CENTER, 100);
}

void CFilePermissionManagerDlg::UpdatePermissionList()
{
    // 清空列表
    m_listPermissions.DeleteAllItems();

    // 添加权限数据
    for (size_t i = 0; i < m_permissions.size(); i++)
    {
        const auto& perm = m_permissions[i];

        int nItem = m_listPermissions.InsertItem(i, CString(perm.username.c_str()));
        m_listPermissions.SetItemText(nItem, 1, CString(perm.fileName.c_str()));
        m_listPermissions.SetItemText(nItem, 2, CString(perm.permission.c_str()));
    }
}

bool CFilePermissionManagerDlg::LoadAllPermissions()
{
    if (!m_pNetworkManager)
    {
        AfxMessageBox(_T("网络管理器未初始化！"));
        return false;
    }

    // 发送请求：FILE_PERM_LIST_ALL
    std::string request = "FILE_PERM_LIST_ALL\n\n";
    std::string response = m_pNetworkManager->SendRequest(request);

    // 解析响应
    std::istringstream iss(response);
    std::string line;
    std::getline(iss, line);

    if (line.find("SUCCESS") == std::string::npos)
    {
        AfxMessageBox(_T("加载权限列表失败！"));
        return false;
    }

    // 解析格式：SUCCESS|总数|用户1|文件1|权限1|用户2|文件2|权限2...
    size_t pos = 0;
    std::vector<std::string> tokens;
    std::string delimiter = "|";

    while ((pos = line.find(delimiter)) != std::string::npos)
    {
        tokens.push_back(line.substr(0, pos));
        line.erase(0, pos + delimiter.length());
    }
    tokens.push_back(line); // 最后一个token

    if (tokens.size() < 2)
    {
        AfxMessageBox(_T("权限列表为空！"));
        m_permissions.clear();
        UpdatePermissionList();
        return true;
    }

    // tokens[0] = "SUCCESS", tokens[1] = 总数
    int totalCount = std::stoi(tokens[1]);

    // 清空原有数据
    m_permissions.clear();

    // 解析权限数据（每3个token一组：用户名、文件名、权限）
    for (size_t i = 2; i + 2 < tokens.size(); i += 3)
    {
        PermissionEntry entry;
        entry.username = tokens[i];
        entry.fileName = tokens[i + 1];
        entry.permission = tokens[i + 2];
        m_permissions.push_back(entry);
    }

    // 更新列表显示
    UpdatePermissionList();

    CString msg;
    msg.Format(_T("成功加载 %d 条权限记录"), (int)m_permissions.size());
    SetDlgItemText(IDOK, msg);

    return true;
}

void CFilePermissionManagerDlg::ClearInputFields()
{
    m_editUsername.SetWindowText(_T(""));
    m_editFileName.SetWindowText(_T(""));
    m_editPermission.SetWindowText(_T(""));
}

void CFilePermissionManagerDlg::OnBnClickedBtnAdd()
{
    if (!m_pNetworkManager)
    {
        AfxMessageBox(_T("网络管理器未初始化！"));
        return;
    }

    // 获取输入
    CString username, fileName, permission;
    m_editUsername.GetWindowText(username);
    m_editFileName.GetWindowText(fileName);
    m_editPermission.GetWindowText(permission);

    if (username.IsEmpty() || fileName.IsEmpty() || permission.IsEmpty())
    {
        AfxMessageBox(_T("请填写完整的信息！"));
        return;
    }

    // 验证权限格式（只能包含 R、W、O、X）
    CString validChars = _T("RWOX");
    for (int i = 0; i < permission.GetLength(); i++)
    {
        if (validChars.Find(permission[i]) == -1)
        {
            AfxMessageBox(_T("权限只能包含 R、W、O、X 字符！"));
            return;
        }
    }

    // 发送请求：FILE_PERM_ADD|用户名|文件名|权限
    std::string request = "FILE_PERM_ADD|";
    request += std::string(CT2A(username)) + "|";
    request += std::string(CT2A(fileName)) + "|";
    request += std::string(CT2A(permission)) + "\n\n";

    std::string response = m_pNetworkManager->SendRequest(request);

    if (response.find("SUCCESS") != std::string::npos)
    {
        AfxMessageBox(_T("添加权限成功！"));
        ClearInputFields();
        LoadAllPermissions(); // 刷新列表
    }
    else
    {
        AfxMessageBox(_T("添加权限失败！"));
    }
}

void CFilePermissionManagerDlg::OnBnClickedBtnDelete()
{
    if (!m_pNetworkManager)
    {
        AfxMessageBox(_T("网络管理器未初始化！"));
        return;
    }

    // 获取选中的项
    POSITION pos = m_listPermissions.GetFirstSelectedItemPosition();
    if (pos == NULL)
    {
        AfxMessageBox(_T("请选择要删除的权限！"));
        return;
    }

    int nItem = m_listPermissions.GetNextSelectedItem(pos);
    if (nItem < 0 || nItem >= (int)m_permissions.size())
    {
        AfxMessageBox(_T("无效的选择！"));
        return;
    }

    const auto& perm = m_permissions[nItem];

    // 确认删除
    CString msg;
    msg.Format(_T("确定要删除用户 %s 对文件 %s 的权限吗？"),
        CString(perm.username.c_str()),
        CString(perm.fileName.c_str()));

    if (AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;

    // 发送请求：FILE_PERM_REMOVE|用户名|文件名
    std::string request = "FILE_PERM_REMOVE|";
    request += perm.username + "|";
    request += perm.fileName + "\n\n";

    std::string response = m_pNetworkManager->SendRequest(request);

    if (response.find("SUCCESS") != std::string::npos)
    {
        AfxMessageBox(_T("删除权限成功！"));
        LoadAllPermissions(); // 刷新列表
    }
    else
    {
        AfxMessageBox(_T("删除权限失败！"));
    }
}

void CFilePermissionManagerDlg::OnBnClickedBtnRefresh()
{
    LoadAllPermissions();
}

void CFilePermissionManagerDlg::OnBnClickedBtnGrantCapability()
{
    if (!m_pNetworkManager)
    {
        AfxMessageBox(_T("网络管理器未初始化！"));
        return;
    }

    CString username, fileName, permission;
    m_editUsername.GetWindowText(username);
    m_editFileName.GetWindowText(fileName);
    m_editPermission.GetWindowText(permission);

    if (username.IsEmpty() || fileName.IsEmpty() || permission.IsEmpty())
    {
        AfxMessageBox(_T("请先填写用户名、文件名和权限！"));
        return;
    }

    std::string permStr = CT2A(permission);
    int actionValue = 0;
    if (permStr == "R") actionValue = 0;
    else if (permStr == "W") actionValue = 1;
    else if (permStr == "S") actionValue = 2;
    else if (permStr == "U") actionValue = 3;
    else actionValue = 0;

    std::string request = "DAC_GRANT_CAPABILITY|";
    request += std::string(CT2A(fileName)) + "|";
    request += std::string(CT2A(username)) + "|";
    request += std::to_string(actionValue) + "|";
    request += m_currentAdminUsername + "|7\n\n";

    std::string response = m_pNetworkManager->SendRequest(request);
    if (response.find("SUCCESS") != std::string::npos)
    {
        AfxMessageBox(_T("Capability 签发成功！"));
    }
    else
    {
        AfxMessageBox(_T("Capability 签发失败！"));
    }
}

void CFilePermissionManagerDlg::OnNMClickListPermissions(NMHDR* pNMHDR, LRESULT* pResult)
{
    LPNMITEMACTIVATE pNMItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);

    // 获取选中的项
    int nItem = pNMItemActivate->iItem;
    if (nItem >= 0 && nItem < (int)m_permissions.size())
    {
        const auto& perm = m_permissions[nItem];

        // 将选中的权限信息显示到输入框
        m_editUsername.SetWindowText(CString(perm.username.c_str()));
        m_editFileName.SetWindowText(CString(perm.fileName.c_str()));
        m_editPermission.SetWindowText(CString(perm.permission.c_str()));
    }

    *pResult = 0;
}
