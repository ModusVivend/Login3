#include "pch.h"
#include "FileManagerDlg.h"
#include "InputDialog.h"
#include "SecurityLabelDlg.h"
#include "resource.h"
#include <sstream>

IMPLEMENT_DYNAMIC(FileManagerDlg, CDialogEx)

FileManagerDlg::FileManagerDlg(NetworkManager& networkManager,
                               DACClient& dacClient,
                               const std::string& username,
                               CWnd* pParent)
    : CDialogEx(IDD_FILE_MANAGER, pParent)
    , m_networkManager(networkManager)
    , m_dacClient(dacClient)
    , m_fileManager(networkManager, dacClient)
    , m_username(username)
{
    m_fileManager.SetCurrentUser(username);
}

FileManagerDlg::~FileManagerDlg()
{
}

void FileManagerDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_FILE_LIST, m_fileList);
    DDX_Control(pDX, IDC_EDIT_CONTENT, m_editContent);
    DDX_Control(pDX, IDC_BTN_FILE_CREATE, m_btnCreate);
    DDX_Control(pDX, IDC_BTN_FILE_EDIT, m_btnEdit);
    DDX_Control(pDX, IDC_BTN_FILE_DELETE, m_btnDelete);
    DDX_Control(pDX, IDC_BTN_FILE_SHARE, m_btnShare);
    DDX_Control(pDX, IDC_BTN_FILE_REFRESH, m_btnRefresh);
    DDX_Control(pDX, IDC_BTN_SET_LABEL, m_btnSetLabel);
}

BEGIN_MESSAGE_MAP(FileManagerDlg, CDialogEx)
    ON_BN_CLICKED(IDC_BTN_FILE_CREATE, &FileManagerDlg::OnBnClickedBtnCreate)
    ON_BN_CLICKED(IDC_BTN_FILE_EDIT, &FileManagerDlg::OnBnClickedBtnEdit)
    ON_BN_CLICKED(IDC_BTN_FILE_DELETE, &FileManagerDlg::OnBnClickedBtnDelete)
    ON_BN_CLICKED(IDC_BTN_FILE_SHARE, &FileManagerDlg::OnBnClickedBtnShare)
    ON_BN_CLICKED(IDC_BTN_FILE_REFRESH, &FileManagerDlg::OnBnClickedBtnRefresh)
    ON_BN_CLICKED(IDC_BTN_SET_LABEL, &FileManagerDlg::OnBnClickedBtnSetLabel)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_FILE_LIST, &FileManagerDlg::OnFileListItemChanged)
    ON_NOTIFY(NM_DBLCLK, IDC_FILE_LIST, &FileManagerDlg::OnFileListDblClick)
END_MESSAGE_MAP()

BOOL FileManagerDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    // 设置标题
    CString title;
    title.Format(_T("文件管理 - %s"), CString(m_username.c_str()));
    SetWindowText(title);

    // 初始化文件列表
    InitFileList();

    // 刷新文件列表
    RefreshFileList();

    // 初始时禁用编辑和删除按钮
    m_btnEdit.EnableWindow(FALSE);
    m_btnDelete.EnableWindow(FALSE);
    m_btnShare.EnableWindow(FALSE);
    m_btnSetLabel.EnableWindow(FALSE);

    return TRUE;
}

void FileManagerDlg::InitFileList()
{
    // 设置列表样式
    m_fileList.SetExtendedStyle(
        m_fileList.GetExtendedStyle() | 
        LVS_EX_FULLROWSELECT | 
        LVS_EX_GRIDLINES
    );

    // 添加列（新增“密级”列）
    m_fileList.InsertColumn(0, _T("文件名"), LVCFMT_LEFT, 180);
    m_fileList.InsertColumn(1, _T("所有者"), LVCFMT_LEFT, 90);
    m_fileList.InsertColumn(2, _T("密级"), LVCFMT_CENTER, 80);  // 新增
    m_fileList.InsertColumn(3, _T("大小"), LVCFMT_RIGHT, 70);
    m_fileList.InsertColumn(4, _T("创建时间"), LVCFMT_LEFT, 130);
    m_fileList.InsertColumn(5, _T("权限"), LVCFMT_LEFT, 110);
}

void FileManagerDlg::RefreshFileList()
{
    m_fileList.DeleteAllItems();

    auto files = m_fileManager.GetMyFiles();

    for (size_t i = 0; i < files.size(); i++)
    {
        const auto& file = files[i];

        int index = m_fileList.InsertItem(i, CString(file.fileName.c_str()));
        
        m_fileList.SetItemText(index, 1, CString(file.owner.c_str()));
        
        // 获取文件密级
        ResourceInfo resInfo = m_dacClient.GetResourceInfo(file.fileId);
        CString labelText = CA2T(DACClient::GetSecurityLabelDescription(resInfo.securityLabel).c_str(), CP_UTF8);
        m_fileList.SetItemText(index, 2, labelText);
        
        m_fileList.SetItemText(index, 3, CString(FileManagerClient::FormatFileSize(file.fileSize).c_str()));
        m_fileList.SetItemText(index, 4, CString(file.createdTime.c_str()));
        m_fileList.SetItemText(index, 5, CString(FileManagerClient::GetPermissionDescription(file.permissions).c_str()));

        // 保存文件ID到ItemData
        m_fileList.SetItemData(index, (DWORD_PTR)new std::string(file.fileId));
    }

    CString statusMsg;
    statusMsg.Format(_T("就绪: 共 %d 个文件"), files.size());
    SetDlgItemText(IDC_STATIC_STATUS, statusMsg);
}

void FileManagerDlg::ShowFileContent(const std::string& fileId)
{
    std::string content;
    bool success = m_fileManager.ReadFile(fileId, content);
    
    if (success)
    {
        // 成功读取，即使内容为空
        m_editContent.SetWindowText(CString(content.c_str()));
        
        CString statusMsg;
        statusMsg.Format(_T("已加载: %d 字节"), static_cast<int>(content.length()));
        SetDlgItemText(IDC_STATIC_STATUS, statusMsg);
    }
    else
    {
        MessageBox(_T("无法读取文件内容，可能没有读取权限"), _T("错误"), MB_ICONERROR);
        m_editContent.SetWindowText(_T(""));
    }
}

std::string FileManagerDlg::GetSelectedFileId()
{
    POSITION pos = m_fileList.GetFirstSelectedItemPosition();
    if (pos == NULL)
        return "";

    int index = m_fileList.GetNextSelectedItem(pos);
    std::string* pFileId = (std::string*)m_fileList.GetItemData(index);
    
    return pFileId ? *pFileId : "";
}

// 创建文件
void FileManagerDlg::OnBnClickedBtnCreate()
{
    // 输入文件名
    CString fileName;
    if (!InputBox(_T("创建文件"), _T("请输入文件名:"), fileName) || fileName.IsEmpty())
        return;

    // 获取内容
    CString content;
    m_editContent.GetWindowText(content);

    std::string fileId;
    bool success = m_fileManager.CreateFile(
        std::string(CT2A(fileName)),
        std::string(CT2A(content)),
        fileId
    );

    if (success)
    {
        MessageBox(_T("文件创建成功！"), _T("提示"), MB_ICONINFORMATION);
        RefreshFileList();
        m_editContent.SetWindowText(_T(""));
    }
    else
    {
        MessageBox(_T("文件创建失败！"), _T("错误"), MB_ICONERROR);
    }
}

// 编辑文件
void FileManagerDlg::OnBnClickedBtnEdit()
{
    std::string fileId = GetSelectedFileId();
    if (fileId.empty())
    {
        MessageBox(_T("请先选择要编辑的文件"), _T("提示"), MB_ICONWARNING);
        return;
    }

    // 检查是否有编辑权限
    if (!m_fileManager.CanEdit(fileId))
    {
        MessageBox(_T("您没有编辑此文件的权限"), _T("错误"), MB_ICONERROR);
        return;
    }

    // 获取编辑后的内容
    CString newContent;
    m_editContent.GetWindowText(newContent);

    if (MessageBox(_T("确认保存修改?"), _T("确认"), MB_YESNO | MB_ICONQUESTION) == IDYES)
    {
        bool success = m_fileManager.EditFile(fileId, std::string(CT2A(newContent)));

        if (success)
        {
            MessageBox(_T("文件保存成功！"), _T("提示"), MB_ICONINFORMATION);
            RefreshFileList();
        }
        else
        {
            MessageBox(_T("文件保存失败！"), _T("错误"), MB_ICONERROR);
        }
    }
}

// 删除文件
void FileManagerDlg::OnBnClickedBtnDelete()
{
    std::string fileId = GetSelectedFileId();
    if (fileId.empty())
    {
        MessageBox(_T("请先选择要删除的文件"), _T("提示"), MB_ICONWARNING);
        return;
    }

    // 检查是否有删除权限
    if (!m_fileManager.CanDelete(fileId))
    {
        MessageBox(_T("您没有删除此文件的权限"), _T("错误"), MB_ICONERROR);
        return;
    }

    if (MessageBox(_T("确认删除此文件?"), _T("确认"), MB_YESNO | MB_ICONQUESTION) == IDYES)
    {
        bool success = m_fileManager.DeleteFile(fileId);

        if (success)
        {
            MessageBox(_T("文件删除成功！"), _T("提示"), MB_ICONINFORMATION);
            m_editContent.SetWindowText(_T(""));
            RefreshFileList();
        }
        else
        {
            MessageBox(_T("文件删除失败！"), _T("错误"), MB_ICONERROR);
        }
    }
}

// 分享文件
void FileManagerDlg::OnBnClickedBtnShare()
{
    std::string fileId = GetSelectedFileId();
    if (fileId.empty())
    {
        MessageBox(_T("请先选择要分享的文件"), _T("提示"), MB_ICONWARNING);
        return;
    }

    // 检查是否是所有者
    if (!m_fileManager.IsOwner(fileId))
    {
        MessageBox(_T("只有文件所有者可以分享文件"), _T("错误"), MB_ICONERROR);
        return;
    }

    // 输入目标用户名
    CString targetUser;
    if (!InputBox(_T("分享文件"), _T("请输入要分享给的用户名:"), targetUser) || targetUser.IsEmpty())
        return;

    // 询问权限级别
    int result = MessageBox(_T("是否允许对方编辑文件?\n\n是 - 可编辑\n否 - 只读"), 
                           _T("权限设置"), MB_YESNOCANCEL | MB_ICONQUESTION);

    if (result == IDCANCEL)
        return;

    bool canEdit = (result == IDYES);

    bool success = m_fileManager.ShareFile(fileId, std::string(CT2A(targetUser)), canEdit);

    if (success)
    {
        CString msg;
        msg.Format(_T("文件已分享给 %s (%s)"), targetUser, canEdit ? _T("可编辑") : _T("只读"));
        MessageBox(msg, _T("成功"), MB_ICONINFORMATION);
    }
    else
    {
        MessageBox(_T("文件分享失败！"), _T("错误"), MB_ICONERROR);
    }
}

// 刷新
void FileManagerDlg::OnBnClickedBtnRefresh()
{
    RefreshFileList();
}

// 列表项改变
void FileManagerDlg::OnFileListItemChanged(NMHDR* pNMHDR, LRESULT* pResult)
{
    LPNMLISTVIEW pNMLV = reinterpret_cast<LPNMLISTVIEW>(pNMHDR);

    if (pNMLV->uChanged & LVIF_STATE)
    {
        if (pNMLV->uNewState & LVIS_SELECTED)
        {
            std::string fileId = GetSelectedFileId();
            if (!fileId.empty())
            {
                // 更新按钮状态
                m_btnEdit.EnableWindow(m_fileManager.CanEdit(fileId));
                m_btnDelete.EnableWindow(m_fileManager.CanDelete(fileId));
                m_btnShare.EnableWindow(m_fileManager.IsOwner(fileId));
                
                // 设置密级按钮：所有者和安全管理员可用
                m_btnSetLabel.EnableWindow(TRUE);

                // 显示文件内容
                ShowFileContent(fileId);
            }
        }
    }

    *pResult = 0;
}

// 双击文件
void FileManagerDlg::OnFileListDblClick(NMHDR* pNMHDR, LRESULT* pResult)
{
    std::string fileId = GetSelectedFileId();
    if (!fileId.empty())
    {
        ShowFileContent(fileId);
    }

    *pResult = 0;
}

// 输入框工具方法
BOOL FileManagerDlg::InputBox(LPCTSTR lpszTitle, LPCTSTR lpszPrompt, CString& value)
{
    CInputDialog dlg;
    dlg.m_strTitle = lpszTitle;
    dlg.m_strPrompt = lpszPrompt;
    
    if (dlg.DoModal() == IDOK)
    {
        value = dlg.m_strInput;
        return TRUE;
    }
    
    return FALSE;
}

// 设置文件密级
void FileManagerDlg::OnBnClickedBtnSetLabel()
{
    std::string fileId = GetSelectedFileId();
    if (fileId.empty())
    {
        MessageBox(_T("请先选择要设置密级的文件"), _T("提示"), MB_ICONWARNING);
        return;
    }

    // 获取当前密级
    ResourceInfo resInfo = m_dacClient.GetResourceInfo(fileId);
    
    // 显示密级选择对话框
    CSecurityLabelDlg dlg(resInfo.securityLabel, this);
    
    if (dlg.DoModal() == IDOK)
    {
        SecurityLabel newLabel = dlg.GetSelectedLabel();
        
        // 调用 DAC 设置密级
        bool success = m_dacClient.SetResourceSecurityLabel(fileId, newLabel);
        
        if (success)
        {
            CString successMsg;
            successMsg.Format(
                _T("文件密级已设置为: %s\n\n") 
                _T("✅ MAC规则将自动生效：\n")
                _T("  · 用户不能读取高于自己密级的文件\n")
                _T("  · 用户不能写入低于自己密级的文件"),
                CString(DACClient::GetSecurityLabelDescription(newLabel).c_str())
            );
            MessageBox(successMsg, _T("成功"), MB_ICONINFORMATION);
            
            // 刷新列表
            RefreshFileList();
        }
        else
        {
            MessageBox(
                _T("设置密级失败！\n\n")
                _T("可能原因：\n")
                _T("· 您不是文件所有者\n")
                _T("· 您不是安全管理员\n")
                _T("· MongoDB 服务未连接"),
                _T("错误"), 
                MB_ICONERROR
            );
        }
    }
}
