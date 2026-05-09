using System.Windows;
using Microsoft.Win32;

namespace LocalPasswordAuditTool;

public partial class MainWindow : Window
{
    private CancellationTokenSource? _cts;

    public MainWindow()
    {
        InitializeComponent();
    }

    private void BrowseInputButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Filter = "Text Files (*.txt)|*.txt|All Files (*.*)|*.*"
        };

        if (dialog.ShowDialog() == true)
        {
            InputBox.Text = dialog.FileName;
        }
    }

    private void BrowseOutputButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new SaveFileDialog
        {
            Filter = "CSV Files (*.csv)|*.csv|All Files (*.*)|*.*",
            FileName = OutputBox.Text
        };

        if (dialog.ShowDialog() == true)
        {
            OutputBox.Text = dialog.FileName;
        }
    }

    private void BrowseHotCacheButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new SaveFileDialog
        {
            Filter = "Text Files (*.txt)|*.txt|All Files (*.*)|*.*",
            FileName = HotCacheBox.Text
        };

        if (dialog.ShowDialog() == true)
        {
            HotCacheBox.Text = dialog.FileName;
        }
    }

    private async void StartButton_Click(object sender, RoutedEventArgs e)
    {
        if (!int.TryParse(PortBox.Text, out int port))
        {
            MessageBox.Show("端口必须是整数。", "参数错误", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        if (!int.TryParse(ConcurrencyBox.Text, out int concurrency) || concurrency <= 0)
        {
            MessageBox.Show("并发数必须是正整数。", "参数错误", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        if (string.IsNullOrWhiteSpace(UserBox.Text))
        {
            MessageBox.Show("Username 不能为空。", "参数错误", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        var config = new RunConfig(
            HostBox.Text.Trim(),
            port,
            UserBox.Text.Trim(),
            InputBox.Text.Trim(),
            OutputBox.Text.Trim(),
            StopOnSuccessBox.IsChecked == true,
            concurrency,
            DedupBox.IsChecked == true,
            CommonFirstBox.IsChecked == true,
            HotCacheBox.Text.Trim()
        );

        SetUiState(isRunning: true);
        _cts = new CancellationTokenSource();

        var runner = new AuditRunner();
        var progress = new Progress<AuditProgress>(UpdateProgress);

        try
        {
            LogBox.Clear();
            await runner.RunAsync(config, progress, AppendLogLine, _cts.Token);
            AppendLogLine("测试完成。");
        }
        catch (OperationCanceledException)
        {
            AppendLogLine("已取消测试。");
        }
        catch (Exception ex)
        {
            AppendLogLine($"发生错误: {ex.Message}");
        }
        finally
        {
            SetUiState(isRunning: false);
        }
    }

    private void CancelButton_Click(object sender, RoutedEventArgs e)
    {
        _cts?.Cancel();
    }

    private void UpdateProgress(AuditProgress progress)
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.Invoke(() => UpdateProgress(progress));
            return;
        }

        if (progress.Percent.HasValue)
        {
            ProgressBar.Value = progress.Percent.Value;
        }

        if (progress.Total.HasValue)
        {
            ProgressText.Text = $"进度: {progress.Percent ?? 0}% ({progress.Completed}/{progress.Total})";
        }
        else
        {
            ProgressText.Text = $"进度: {progress.Completed} (总数未知)";
        }
    }

    private void AppendLogLine(string message)
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.Invoke(() => AppendLogLine(message));
            return;
        }

        LogBox.AppendText(message + Environment.NewLine);
        LogBox.ScrollToEnd();
    }

    private void SetUiState(bool isRunning)
    {
        StartButton.IsEnabled = !isRunning;
        CancelButton.IsEnabled = isRunning;
    }
}
