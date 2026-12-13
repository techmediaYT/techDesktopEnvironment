using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;

namespace TechDEPreview;

internal static class Program
{
    [STAThread]
    static void Main()
    {
        ApplicationConfiguration.Initialize();
        Application.Run(new PreviewForm());
    }
}

internal sealed class PreviewForm : Form
{
    private readonly TextBox log = new()
    {
        Dock = DockStyle.Fill,
        Multiline = true,
        ReadOnly = true,
        ScrollBars = ScrollBars.Vertical,
        BackColor = Color.FromArgb(18, 20, 26),
        ForeColor = Color.Gainsboro,
        Font = new Font("Consolas", 10),
        BorderStyle = BorderStyle.None
    };
    private readonly Label status = new()
    {
        Dock = DockStyle.Top,
        Height = 34,
        Text = "Preparing techDE Preview…",
        TextAlign = ContentAlignment.MiddleLeft,
        Padding = new Padding(12, 0, 0, 0),
        ForeColor = Color.White,
        BackColor = Color.FromArgb(35, 39, 49)
    };
    private Process? qemu;
    private readonly string root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "techDE Preview");
    private bool closing;

    public PreviewForm()
    {
        Text = "techDE Preview";
        Icon = SystemIcons.Application;
        MinimumSize = new Size(720, 440);
        Size = new Size(1000, 650);
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = Color.FromArgb(18, 20, 26);
        Controls.Add(log);
        Controls.Add(status);
        Shown += async (_, _) => await StartVmAsync();
        FormClosing += (_, _) => { closing = true; StopVm(); };
    }

    private void Write(string message)
    {
        if (InvokeRequired) { BeginInvoke(new Action(() => Write(message))); return; }
        log.AppendText($"[{DateTime.Now:HH:mm:ss}] {message}{Environment.NewLine}");
    }

    private void SetStatus(string message)
    {
        if (InvokeRequired) { BeginInvoke(new Action(() => SetStatus(message))); return; }
        status.Text = message;
    }

    private string NeedFile(string path, string message)
    {
        if (!File.Exists(path)) throw new FileNotFoundException(message, path);
        return path;
    }

    private async Task StartVmAsync()
    {
        try
        {
            SetStatus("Extracting the bundled Linux environment (first launch only)…");
            await Task.Run(EnsurePayloadExtracted);
            string qemuDir = Path.Combine(root, "runtime", "qemu");
            string qemuExe = NeedFile(Path.Combine(qemuDir, "qemu-system-x86_64.exe"), "Portable QEMU is missing. Re-extract the complete package.");
            string qemuImg = NeedFile(Path.Combine(qemuDir, "qemu-img.exe"), "qemu-img.exe is missing from runtime\\qemu.");
            string data = Path.Combine(root, "data");
            Directory.CreateDirectory(data);
            string baseImage = Path.Combine(data, "ubuntu-26.04-cloudimg-amd64.img");
            string packagedBase = NeedFile(Path.Combine(root, "assets", "ubuntu-26.04-cloudimg-amd64.img"), "Ubuntu cloud image is missing from assets.");
            if (!File.Exists(baseImage)) File.Copy(packagedBase, baseImage);
            string disk = Path.Combine(data, "techde-preview.qcow2");
            if (!File.Exists(disk))
            {
                SetStatus("Creating virtual disk…");
                Write("Creating the virtual disk (first launch only).");
                using var img = StartProcess(qemuImg, new[] { "create", "-f", "qcow2", "-F", "qcow2", "-b", baseImage, disk, "40G" }, false);
                await img.WaitForExitAsync();
                if (img.ExitCode != 0) throw new InvalidOperationException("qemu-img could not create the virtual disk.");
            }
            string seed = Path.Combine(data, "seed.iso");
            if (!File.Exists(seed))
                File.Copy(NeedFile(Path.Combine(root, "assets", "seed.iso"), "Cloud-init seed ISO is missing from assets."), seed);

            string qemuData = Path.Combine(root, "runtime", "share", "qemu");
            var common = new List<string> {
                "-L", qemuData, "-name", "techDE Preview",
                "-smp", "2", "-m", "4096", "-display", "sdl,gl=off", "-vga", "virtio",
                "-usb", "-device", "usb-tablet", // absolute pointer: no mouse grab needed, cursor tracks the host
                "-device", "virtio-net-pci,netdev=n1", "-netdev", "user,id=n1",
                "-drive", $"if=virtio,format=qcow2,file={disk}",
                "-drive", $"file={seed},media=cdrom,readonly=on",
                "-boot", "order=c", "-rtc", "base=utc", "-no-reboot"
            };

            Write("Checking whether this QEMU build supports WHPX…");
            string accelHelp = await CaptureAsync(qemuExe, new[] { "-accel", "help" });
            bool whpxListed = accelHelp.Split('\n').Any(x => x.Trim().Equals("whpx", StringComparison.OrdinalIgnoreCase));
            if (whpxListed)
            {
                Write("WHPX is supported by this QEMU build. Trying hardware acceleration…");
                SetStatus("Starting with WHPX acceleration…");
                int code = await RunQemuAsync(qemuExe, common, "whpx");
                if (closing) return;
                Write($"WHPX QEMU exited with code {code}.");
                if (code == 0) { SetStatus("VM stopped."); return; }
                Write("WHPX failed. Falling back to software emulation (TCG).");
            }
            else Write("WHPX is unavailable; using software emulation (TCG).");

            if (closing) return;
            SetStatus("Running techDE Preview (TCG software emulation)…");
            await RunQemuAsync(qemuExe, common, "tcg");
            if (!closing) SetStatus("VM stopped.");
        }
        catch (Exception ex)
        {
            SetStatus("Could not start techDE Preview.");
            Write("ERROR: " + ex.Message);
            MessageBox.Show(this, ex.Message, "techDE Preview", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    private Process StartProcess(string exe, IEnumerable<string> args, bool redirect)
    {
        var psi = new ProcessStartInfo(exe) { UseShellExecute = false, CreateNoWindow = true };
        foreach (string arg in args) psi.ArgumentList.Add(arg);
        if (redirect) { psi.RedirectStandardOutput = true; psi.RedirectStandardError = true; }
        return Process.Start(psi) ?? throw new InvalidOperationException($"Could not start {Path.GetFileName(exe)}.");
    }

    private async Task<string> CaptureAsync(string exe, IEnumerable<string> args)
    {
        using var p = StartProcess(exe, args, true);
        string stdout = await p.StandardOutput.ReadToEndAsync();
        string stderr = await p.StandardError.ReadToEndAsync();
        await p.WaitForExitAsync();
        return stdout + Environment.NewLine + stderr;
    }

    private async Task<int> RunQemuAsync(string exe, List<string> common, string accel)
    {
        // "-apic" only works around the Ubuntu IO-APIC timer panic under TCG. With WHPX it
        // removes the guest timer source (kernel clock freezes right after virtio_blk), so
        // WHPX gets a normal CPU. (kernel-irqchip=off is suspected of causing guest-wide segfault
        // storms (identical fault address in every process), so the default irqchip is used.)
        bool whpx = accel == "whpx";
        var args = new List<string> {
            "-machine", $"pc,accel={accel}",
            "-cpu", whpx ? "qemu64" : "qemu64,-apic"
        };
        args.AddRange(common);
        qemu = StartProcess(exe, args, true);
        qemu.OutputDataReceived += (_, e) => { if (e.Data is not null) Write(e.Data); };
        qemu.ErrorDataReceived += (_, e) => { if (e.Data is not null) Write(e.Data); };
        qemu.BeginOutputReadLine();
        qemu.BeginErrorReadLine();
        await qemu.WaitForExitAsync();
        int result = qemu.ExitCode;
        qemu.Dispose();
        qemu = null;
        return result;
    }


    private void EnsurePayloadExtracted()
    {
        const string version = "0.2.1";
        Directory.CreateDirectory(root);
        string marker = Path.Combine(root, ".payload-version");
        if (File.Exists(marker) && File.ReadAllText(marker).Trim() == version &&
            File.Exists(Path.Combine(root, "runtime", "qemu", "qemu-system-x86_64.exe")) &&
            File.Exists(Path.Combine(root, "assets", "seed.iso")))
            return;

        string? resource = typeof(Program).Assembly.GetManifestResourceNames()
            .FirstOrDefault(n => n.EndsWith("Bundle.zip", StringComparison.Ordinal));
        if (resource is null) throw new InvalidOperationException("The embedded VM payload is missing from this EXE.");
        string staging = Path.Combine(root, ".payload-staging");
        if (Directory.Exists(staging)) Directory.Delete(staging, true);
        Directory.CreateDirectory(staging);

        using (Stream input = typeof(Program).Assembly.GetManifestResourceStream(resource)
            ?? throw new InvalidOperationException("Could not read the embedded VM payload."))
        using (var archive = new System.IO.Compression.ZipArchive(input, System.IO.Compression.ZipArchiveMode.Read))
        {
            foreach (var entry in archive.Entries)
            {
                string destination = Path.GetFullPath(Path.Combine(staging, entry.FullName));
                string prefix = Path.GetFullPath(staging) + Path.DirectorySeparatorChar;
                if (!destination.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("The embedded payload contains an unsafe path.");
                if (entry.FullName.EndsWith("/", StringComparison.Ordinal) ||
                    entry.FullName.EndsWith("\\", StringComparison.Ordinal))
                {
                    Directory.CreateDirectory(destination);
                    continue;
                }
                Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
                using Stream source = entry.Open();
                using Stream target = File.Create(destination);
                source.CopyTo(target);
            }
        }

        foreach (string name in new[] { "runtime", "assets" })
        {
            string oldPath = Path.Combine(root, name);
            string newPath = Path.Combine(staging, name);
            if (!Directory.Exists(newPath)) throw new InvalidDataException($"Embedded payload is missing {name}.");
            if (Directory.Exists(oldPath)) Directory.Delete(oldPath, true);
            Directory.Move(newPath, oldPath);
        }
        Directory.Delete(staging, true);
        File.WriteAllText(marker, version);
    }

    private void StopVm()
    {
        try { if (qemu is { HasExited: false }) qemu.Kill(true); } catch { }
    }
}
