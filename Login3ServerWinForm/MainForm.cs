using System;
using System.Drawing;
using System.Windows.Forms;
using System.Collections.Generic;

namespace Login3ServerWinForm
{
    public partial class MainForm : Form
    {
        private DatabaseManager _databaseManager;  // SQL Server 数据库管理器
        private NetworkServer _networkServer;

        // UI 控件
        private StatusStrip statusStrip;
        private ToolStripStatusLabel _statusLabel;
        private ToolStripStatusLabel _clientCountLabel;
        private DataGridView _usersDataGridView;
        private ComboBox _userTypeComboBox;
        private ComboBox _approvalStatusComboBox;
        private Button _refreshButton;
        private Button _approveButton;
        private Button _rejectButton;

        public MainForm()
        {
            InitializeComponent();
            InitializeManagers();
        }

        private void InitializeManagers()
        {
            try
            {
                // 初始化数据库管理器 (使用 SQL Server)
                _databaseManager = new DatabaseManager();
                
                // 连接到数据库
                if (!_databaseManager.ConnectToDatabase())
                {
                    MessageBox.Show("SQL Server 数据库连接失败，请检查数据库服务是否启动。\n\n" +
                        "默认连接: DESKTOP-2M1J7JB\\HOS\n" +
                        "数据库: LoginDB\n\n" +
                        "可以修改 db_config.txt 设置连接信息。",
                        "数据库连接错误",
                        MessageBoxButtons.OK,
                        MessageBoxIcon.Error);
                    return;
                }
                
                UpdateStatus("SQL Server 数据库连接成功");
                
                // 初始化网络服务器 (NetworkServer构造函数会自动初始化MongoDB用于DAC权限、FileManager等)
                _networkServer = new NetworkServer(_databaseManager);

                // 订阅网络服务器事件
                _networkServer.OnClientCountChanged += (s, count) =>
                {
                    if (!this.IsHandleCreated)
                    {
                        EventHandler handleCreatedHandler = null;
                        handleCreatedHandler = (sender, e) =>
                        {
                            this.HandleCreated -= handleCreatedHandler;
                            _clientCountLabel.Text = $"客户端连接数: {count}";
                        };
                        this.HandleCreated += handleCreatedHandler;
                    }
                    else if (this.InvokeRequired)
                    {
                        this.Invoke(new Action(() => _clientCountLabel.Text = $"客户端连接数: {count}"));
                    }
                    else
                    {
                        _clientCountLabel.Text = $"客户端连接数: {count}";
                    }
                };

                // 实时状态提示（连接/断开/服务器消息）
                _networkServer.OnClientConnected += (s, ip) => UpdateStatus($"客户端已连接: {ip}");
                _networkServer.OnClientDisconnected += (s, ip) => UpdateStatus($"客户端已断开: {ip}");
                _networkServer.OnMessageReceived += (s, msg) => UpdateStatus(msg);

                LoadUserTypes();
                LoadApprovalStatus();
                UpdateStatus("正在启动服务器...");

                // 异步启动服务器
                _ = _networkServer.StartAsync(8080).ContinueWith(task =>
                {
                    string message = string.Empty;
                    if (task.IsFaulted)
                    {
                        message = $"服务器启动失败: {task.Exception?.InnerException?.Message}";
                    }
                    else
                    {
                        message = "服务器启动成功，监听端口 8080";
                    }

                    if (this.InvokeRequired)
                    {
                        this.Invoke(new Action(() => UpdateStatus(message)));
                    }
                    else
                    {
                        UpdateStatus(message);
                    }
                });
            }
            catch (Exception ex)
            {
                MessageBox.Show($"初始化失败: {ex.Message}", "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void InitializeComponent()
        {
            this.Text = "Login3 服务器管理";
            this.Size = new Size(1000, 600);
            this.StartPosition = FormStartPosition.CenterScreen;

            // 状态栏
            statusStrip = new StatusStrip();
            _statusLabel = new ToolStripStatusLabel("服务器已就绪");
            _statusLabel.Spring = true;
            _statusLabel.TextAlign = ContentAlignment.MiddleLeft;
            _clientCountLabel = new ToolStripStatusLabel("客户端连接数: 0");
            statusStrip.Items.Add(_statusLabel);
            statusStrip.Items.Add(_clientCountLabel);

            // 数据网格
            _usersDataGridView = new DataGridView
            {
                Location = new Point(10, 50),
                Size = new Size(960, 400),
                AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill,
                SelectionMode = DataGridViewSelectionMode.FullRowSelect,
                MultiSelect = false,
                ReadOnly = true,
                AllowUserToAddRows = false
            };

            // 按钮
            _refreshButton = new Button
            {
                Text = "刷新用户列表",
                Location = new Point(10, 460),
                Size = new Size(120, 30)
            };
            _refreshButton.Click += RefreshButton_Click;

            _approveButton = new Button
            {
                Text = "批准用户",
                Location = new Point(140, 460),
                Size = new Size(100, 30)
            };
            _approveButton.Click += ApproveButton_Click;

            _rejectButton = new Button
            {
                Text = "拒绝用户",
                Location = new Point(250, 460),
                Size = new Size(100, 30)
            };
            _rejectButton.Click += RejectButton_Click;

            // 筛选下拉框
            var userTypeLabel = new Label
            {
                Text = "用户类型:",
                Location = new Point(400, 465),
                Size = new Size(70, 20)
            };

            _userTypeComboBox = new ComboBox
            {
                Location = new Point(470, 462),
                Size = new Size(150, 25),
                DropDownStyle = ComboBoxStyle.DropDownList
            };

            var approvalLabel = new Label
            {
                Text = "审批状态:",
                Location = new Point(640, 465),
                Size = new Size(70, 20)
            };

            _approvalStatusComboBox = new ComboBox
            {
                Location = new Point(710, 462),
                Size = new Size(150, 25),
                DropDownStyle = ComboBoxStyle.DropDownList
            };

            // 添加控件到窗体
            this.Controls.Add(_usersDataGridView);
            this.Controls.Add(_refreshButton);
            this.Controls.Add(_approveButton);
            this.Controls.Add(_rejectButton);
            this.Controls.Add(userTypeLabel);
            this.Controls.Add(_userTypeComboBox);
            this.Controls.Add(approvalLabel);
            this.Controls.Add(_approvalStatusComboBox);
            this.Controls.Add(statusStrip);
        }

        private void LoadUserTypes()
        {
            _userTypeComboBox.Items.Clear();
            _userTypeComboBox.Items.Add("全部");
            _userTypeComboBox.Items.Add("普通用户");
            _userTypeComboBox.Items.Add("安全管理员");
            _userTypeComboBox.Items.Add("审计员");
            _userTypeComboBox.SelectedIndex = 0;
        }

        private void LoadApprovalStatus()
        {
            _approvalStatusComboBox.Items.Clear();
            _approvalStatusComboBox.Items.Add("全部");
            _approvalStatusComboBox.Items.Add("待审批");
            _approvalStatusComboBox.Items.Add("已批准");
            _approvalStatusComboBox.Items.Add("已拒绝");
            _approvalStatusComboBox.SelectedIndex = 0;
        }

        private void RefreshButton_Click(object? sender, EventArgs e)
        {
            try
            {
                var users = _databaseManager.GetAllUsers();
                var dataTable = new System.Data.DataTable();
                dataTable.Columns.Add("用户名");
                dataTable.Columns.Add("邮箱");
                dataTable.Columns.Add("电话");
                dataTable.Columns.Add("用户类型");
                dataTable.Columns.Add("审批状态");

                foreach (var user in users)
                {
                    string userType = user.UserType switch
                    {
                        UserType.NORMAL_USER => "普通用户",
                        UserType.SECURITY_ADMIN => "安全管理员",
                        UserType.AUDIT_ADMIN => "审计员",
                        UserType.SYSTEM_ADMIN => "系统管理员",
                        _ => "未知"
                    };

                    string approvalStatus = user.ApprovalStatus switch
                    {
                        UserApprovalStatus.PENDING => "待审批",
                        UserApprovalStatus.APPROVED => "已批准",
                        UserApprovalStatus.REJECTED => "已拒绝",
                        _ => "未知"
                    };

                    dataTable.Rows.Add(user.Username, user.Email, user.Phone, userType, approvalStatus);
                }

                _usersDataGridView.DataSource = dataTable;
                UpdateStatus($"已加载 {users.Count} 个用户");
            }
            catch (Exception ex)
            {
                MessageBox.Show($"刷新用户列表失败: {ex.Message}", "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void ApproveButton_Click(object? sender, EventArgs e)
        {
            if (_usersDataGridView.SelectedRows.Count == 0)
            {
                MessageBox.Show("请选择要批准的用户", "提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            try
            {
                string username = _usersDataGridView.SelectedRows[0].Cells[0].Value.ToString() ?? "";
                bool success = _databaseManager.ApproveUser(username);
                
                if (success)
                {
                    MessageBox.Show("用户已批准", "成功", MessageBoxButtons.OK, MessageBoxIcon.Information);
                    RefreshButton_Click(sender, e);
                }
                else
                {
                    MessageBox.Show("批准用户失败", "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
                }
            }
            catch (Exception ex)
            {
                MessageBox.Show($"批准用户失败: {ex.Message}", "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void RejectButton_Click(object? sender, EventArgs e)
        {
            if (_usersDataGridView.SelectedRows.Count == 0)
            {
                MessageBox.Show("请选择要拒绝的用户", "提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            try
            {
                string username = _usersDataGridView.SelectedRows[0].Cells[0].Value.ToString() ?? "";
                bool success = _databaseManager.RejectUser(username);
                
                if (success)
                {
                    MessageBox.Show("用户已拒绝", "成功", MessageBoxButtons.OK, MessageBoxIcon.Information);
                    RefreshButton_Click(sender, e);
                }
                else
                {
                    MessageBox.Show("拒绝用户失败", "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
                }
            }
            catch (Exception ex)
            {
                MessageBox.Show($"拒绝用户失败: {ex.Message}", "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void UpdateStatus(string message)
        {
            if (this.InvokeRequired)
            {
                this.Invoke(new Action(() => UpdateStatus(message)));
                return;
            }

            _statusLabel.Text = $"{DateTime.Now:HH:mm:ss} - {message}";
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            base.OnFormClosing(e);
            _networkServer?.Stop();
        }
    }
}
