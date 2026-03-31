using System;
using System.IO;
using System.Windows.Forms;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace EGOS
{
    public class MainForm : Form
    {
        private WebView2 webView;
        private Panel browserOverlay;
        private WebView2 browserView;
        private bool browserOpen = false;

        public MainForm()
        {
            this.Text = "EGOS";
            this.Width = 1280;
            this.Height = 800;
            this.MinimumSize = new System.Drawing.Size(900, 600);
            this.StartPosition = FormStartPosition.CenterScreen;
            this.BackColor = System.Drawing.Color.FromArgb(13, 5, 64);

            // Main OS webview
            webView = new WebView2();
            webView.Dock = DockStyle.Fill;
            this.Controls.Add(webView);

            // Browser overlay (hidden, covers browser window area)
            browserOverlay = new Panel();
            browserOverlay.Visible = false;
            browserOverlay.BackColor = System.Drawing.Color.Black;
            this.Controls.Add(browserOverlay);

            browserView = new WebView2();
            browserView.Dock = DockStyle.Fill;
            browserOverlay.Controls.Add(browserView);

            this.Load += MainForm_Load;
            this.Resize += (s, e) => LayoutBrowserOverlay();
        }

        private void LayoutBrowserOverlay()
        {
            // Position browser overlay to cover the browser window area
            int sidebarW = 72;
            int taskbarH = 42;
            int x = sidebarW + 120;
            int y = 50;
            int w = this.ClientSize.Width - sidebarW - 140;
            int h = this.ClientSize.Height - taskbarH - 80;
            browserOverlay.SetBounds(x, y, w, h);
        }

        private async void MainForm_Load(object sender, EventArgs e)
        {
            // Init main OS view
            var env = await CoreWebView2Environment.CreateAsync(null,
                Path.Combine(Path.GetTempPath(), "EGOS_Cache"));
            await webView.EnsureCoreWebView2Async(env);

            webView.CoreWebView2.Settings.AreDefaultContextMenusEnabled = false;
            webView.CoreWebView2.Settings.AreDevToolsEnabled = false;
            webView.CoreWebView2.Settings.IsStatusBarEnabled = false;
            webView.CoreWebView2.Settings.IsZoomControlEnabled = false;

            // Listen for messages from JS
            webView.CoreWebView2.WebMessageReceived += OnWebMessage;

            string htmlPath = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "index.html");
            webView.CoreWebView2.Navigate("file:///" + htmlPath.Replace("\\", "/"));

            // Init browser overlay webview
            LayoutBrowserOverlay();
            var env2 = await CoreWebView2Environment.CreateAsync(null,
                Path.Combine(Path.GetTempPath(), "EGOS_Browser"));
            await browserView.EnsureCoreWebView2Async(env2);
            browserView.CoreWebView2.Settings.IsStatusBarEnabled = false;

            // When user navigates browser, update URL bar in OS
            browserView.CoreWebView2.NavigationCompleted += (sv, ev) =>
            {
                string url = browserView.Source?.ToString() ?? "";
                string title = browserView.CoreWebView2.DocumentTitle ?? "";
                webView.CoreWebView2.PostWebMessageAsString($"NAV_DONE|{url}|{title}");
            };
        }

        private void OnWebMessage(object sender, CoreWebView2WebMessageReceivedEventArgs e)
        {
            string msg = e.TryGetWebMessageAsString();
            if (msg.StartsWith("BROWSER_OPEN|"))
            {
                string url = msg.Substring("BROWSER_OPEN|".Length);
                browserOverlay.Visible = true;
                browserOverlay.BringToFront();
                browserView.CoreWebView2.Navigate(url);
                browserOpen = true;
            }
            else if (msg == "BROWSER_CLOSE")
            {
                browserOverlay.Visible = false;
                browserOpen = false;
            }
            else if (msg.StartsWith("BROWSER_BACK"))
            {
                if (browserView.CanGoBack) browserView.GoBack();
            }
            else if (msg.StartsWith("BROWSER_FORWARD"))
            {
                if (browserView.CanGoForward) browserView.GoForward();
            }
            else if (msg.StartsWith("BROWSER_RELOAD"))
            {
                browserView.Reload();
            }
            else if (msg.StartsWith("BROWSER_NAV|"))
            {
                string url = msg.Substring("BROWSER_NAV|".Length);
                if (browserOpen) browserView.CoreWebView2.Navigate(url);
            }
        }
    }

    static class EntryPoint
    {
        [STAThread]
        static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }
    }
}
