using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Net;
using System.Net.Http;
using System.Runtime.Versioning;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using Microsoft.Win32;

[assembly: TargetFramework(".NETFramework,Version=v4.7.2")]

internal static class Launcher
{
    private const string Title = "PSXseecon";
    private const string RuntimeKey = @"SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64";
    private const string InstallerUrl = "https://aka.ms/vc14/vc_redist.x64.exe";
    private const int UserCancelled = 1223;
    private const int RestartRequired = 3010;
    private const int RestartInitiated = 1641;
    private static readonly Version MinimumRuntimeVersion = new Version(LauncherBuild.MinimumRuntimeVersion);

    [STAThread]
    private static int Main()
    {
        try
        {
            string directory = AppDomain.CurrentDomain.BaseDirectory;
            string applicationPath = Path.Combine(directory, "PSXseecon.exe");
            if (!File.Exists(applicationPath))
                throw new FileNotFoundException("Extract the entire ZIP and run Start PSXseecon.exe next to PSXseecon.exe.");

            if (!IsRuntimeReady())
            {
                string message = "PSXseecon needs the Microsoft Visual C++ v14 x64 Runtime, version "
                    + MinimumRuntimeVersion + " or later.\n\nDownload and install it from Microsoft now?";
                if (MessageBox.Show(message, Title, MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes)
                    return 0;

                int exitCode = ShowInstallationProgress();
                if (exitCode == RestartRequired || exitCode == RestartInitiated)
                {
                    MessageBox.Show("The runtime installer requires a restart. Restart Windows, then run Start PSXseecon.exe again.",
                        Title, MessageBoxButtons.OK, MessageBoxIcon.Information);
                    return exitCode;
                }
                if (exitCode != 0)
                    throw new InvalidOperationException("The Microsoft runtime installer returned error " + exitCode + ".");
                if (!IsRuntimeReady())
                    throw new InvalidOperationException("The required x64 runtime was still missing after installation.");
            }

            using (Process.Start(new ProcessStartInfo(applicationPath) { WorkingDirectory = directory, UseShellExecute = false }))
            {
            }
            return 0;
        }
        catch (Exception error)
        {
            var nativeError = error as Win32Exception;
            if (nativeError != null && nativeError.NativeErrorCode == UserCancelled)
                return UserCancelled;

            MessageBox.Show(error.Message, Title, MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }

    private static bool IsRuntimeReady()
    {
        using (RegistryKey machine = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry64))
        using (RegistryKey runtime = machine.OpenSubKey(RuntimeKey))
        {
            return runtime != null && MeetsRuntimeRequirement(runtime.GetValue("Installed"), runtime.GetValue("Version") as string);
        }
    }

    private static bool MeetsRuntimeRequirement(object installed, string versionText)
    {
        Version version;
        return Equals(installed, 1)
            && versionText != null
            && Version.TryParse(versionText.TrimStart('v', 'V'), out version)
            && version >= MinimumRuntimeVersion;
    }

    private static int ShowInstallationProgress()
    {
        Application.EnableVisualStyles();
        using (var window = new Form
        {
            Text = Title,
            StartPosition = FormStartPosition.CenterScreen,
            FormBorderStyle = FormBorderStyle.FixedDialog,
            ControlBox = false,
            ClientSize = new Size(420, 72)
        })
        {
            window.Controls.Add(new Label
            {
                AutoSize = true,
                Location = new Point(12, 12),
                Text = "Downloading and installing the Microsoft Visual C++ x64 Runtime..."
            });
            window.Controls.Add(new ProgressBar
            {
                Bounds = new Rectangle(12, 36, 396, 18),
                Style = ProgressBarStyle.Marquee
            });

            Task<int> installation = null;
            window.Shown += async (sender, args) =>
            {
                installation = Task.Run(() => DownloadAndInstall());
                try
                {
                    await installation;
                }
                catch (Exception)
                {
                    // Report the error in Main after closing the progress window.
                }
                window.Close();
            };
            window.FormClosing += (sender, args) => args.Cancel = installation == null || !installation.IsCompleted;
            window.ShowDialog();
            return installation.GetAwaiter().GetResult();
        }
    }

    private static async Task<int> DownloadAndInstall()
    {
        string directory = Path.Combine(Path.GetTempPath(), "PSXseecon-vc-redist-" + Guid.NewGuid().ToString("N"));
        string installerPath = Path.Combine(directory, "vc_redist.x64.exe");
        Directory.CreateDirectory(directory);
        try
        {
            using (var download = new FileStream(installerPath, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                await DownloadInstaller(download).ConfigureAwait(false);

            // Hold the file read-only through verification and execution.
            using (File.Open(installerPath, FileMode.Open, FileAccess.Read, FileShare.Read))
            {
                if (!Authenticode.IsSignedByMicrosoft(installerPath))
                    throw new InvalidOperationException("Windows could not verify the Microsoft signature on the runtime installer.");
                if (IsRuntimeReady())
                    return 0;

                var package = FileVersionInfo.GetVersionInfo(installerPath);
                var version = new Version(package.ProductMajorPart, package.ProductMinorPart,
                    package.ProductBuildPart, package.ProductPrivatePart);
                if (version < MinimumRuntimeVersion)
                    throw new InvalidOperationException("Microsoft's download is version " + version
                        + ". This build of PSXseecon needs version " + MinimumRuntimeVersion + " or later.");

                var start = new ProcessStartInfo(installerPath, "/install /passive /norestart")
                {
                    Verb = "runas",
                    UseShellExecute = true,
                    WorkingDirectory = directory
                };
                using (Process installer = Process.Start(start))
                {
                    installer.WaitForExit();
                    return installer.ExitCode;
                }
            }
        }
        finally
        {
            try
            {
                File.Delete(installerPath);
                Directory.Delete(directory);
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }
    }

    private static async Task DownloadInstaller(Stream destination)
    {
        AppContext.SetSwitch("Switch.System.Net.DontEnableSystemDefaultTlsVersions", false);
        ServicePointManager.SecurityProtocol = SecurityProtocolType.SystemDefault;
        using (var http = new HttpClient(new HttpClientHandler { AllowAutoRedirect = false }))
        using (var timeout = new CancellationTokenSource(TimeSpan.FromMinutes(5)))
        {
            var address = new Uri(InstallerUrl);
            for (int redirects = 0; redirects < 5; ++redirects)
            {
                using (HttpResponseMessage response = await http.GetAsync(address, HttpCompletionOption.ResponseHeadersRead,
                    timeout.Token).ConfigureAwait(false))
                {
                    if (response.IsSuccessStatusCode)
                    {
                        using (Stream content = await response.Content.ReadAsStreamAsync().ConfigureAwait(false))
                            await content.CopyToAsync(destination, 81920, timeout.Token).ConfigureAwait(false);
                        return;
                    }

                    int status = (int)response.StatusCode;
                    Uri location = response.Headers.Location;
                    if (status < 300 || status >= 400 || location == null)
                        response.EnsureSuccessStatusCode();

                    address = new Uri(address, location);
                    if (address.Scheme != Uri.UriSchemeHttps)
                        throw new InvalidOperationException("Microsoft's runtime download redirected away from HTTPS.");
                }
            }
            throw new InvalidOperationException("Microsoft's runtime download redirected too many times.");
        }
    }
}
