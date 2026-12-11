using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security;
using System.Windows.Forms;

internal static class OpenDeckInstaller
{
    private const string PluginFileName = "PresentationSource.dll";
    private const string PayloadResourceName = "OpenDeckPayload.zip";
    private static bool elevatedRelaunch;
    private static string extractedPayload;

    [STAThread]
    private static void Main(string[] args)
    {
        elevatedRelaunch = args.Any(a => String.Equals(a, "/elevated", StringComparison.OrdinalIgnoreCase));
        List<string> restoredTargets = ReadRestoredTargets(args);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);

        try
        {
            extractedPayload = ExtractPayload();
            List<string> existing = restoredTargets == null ? FindExistingInstallations() : new List<string>();
            using (var form = new InstallerForm(extractedPayload, existing, GetDefaultInstallFolder(), restoredTargets))
                Application.Run(form);
        }
        catch (Exception ex)
        {
            MessageBox.Show("O instalador não conseguiu iniciar.\r\n\r\n" + ex.Message,
                "Instalador do OpenDeck", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        finally
        {
            TryDeleteDirectory(extractedPayload);
        }
    }

    private static string ExtractPayload()
    {
        string directory = Path.Combine(Path.GetTempPath(), "OpenDeck-Installer-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(directory);
        try
        {
            using (Stream resource = Assembly.GetExecutingAssembly().GetManifestResourceStream(PayloadResourceName))
            {
                if (resource == null)
                    throw new InvalidOperationException("Os arquivos do plugin não foram encontrados no instalador.");
                using (var archive = new ZipArchive(resource, ZipArchiveMode.Read))
                {
                    foreach (ZipArchiveEntry entry in archive.Entries)
                    {
                        string destination = Path.GetFullPath(Path.Combine(directory, entry.FullName));
                        string safeRoot = Path.GetFullPath(directory) + Path.DirectorySeparatorChar;
                        if (!destination.StartsWith(safeRoot, StringComparison.OrdinalIgnoreCase))
                            throw new InvalidDataException("O pacote contém um caminho inválido.");
                        string parent = Path.GetDirectoryName(destination);
                        if (!String.IsNullOrEmpty(parent)) Directory.CreateDirectory(parent);
                        using (Stream input = entry.Open())
                        using (Stream output = File.Create(destination)) input.CopyTo(output);
                    }
                }
            }
            if (!File.Exists(Path.Combine(directory, PluginFileName)))
                throw new InvalidDataException("A DLL do OpenDeck está ausente no pacote.");
            return directory;
        }
        catch
        {
            TryDeleteDirectory(directory);
            throw;
        }
    }

    private static string GetDefaultInstallFolder()
    {
        string documents = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
        return Path.Combine(documents, "Resolume Arena", "Extra Effects", "OpenDeck");
    }

    private static List<string> ReadRestoredTargets(string[] args)
    {
        const string prefix = "/targets:";
        string encoded = args.FirstOrDefault(a => a.StartsWith(prefix, StringComparison.OrdinalIgnoreCase));
        if (encoded == null) return null;
        try
        {
            string decoded = System.Text.Encoding.Unicode.GetString(Convert.FromBase64String(encoded.Substring(prefix.Length)));
            return decoded.Split(new[] { '\n' }, StringSplitOptions.RemoveEmptyEntries).ToList();
        }
        catch (FormatException) { return null; }
    }

    private static List<string> FindExistingInstallations()
    {
        string documents = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
        var roots = new List<string>
        {
            Path.Combine(documents, "Resolume Arena", "Extra Effects"),
            Path.Combine(documents, "Resolume Avenue", "Extra Effects")
        };

        AddProgramFilesRoots(roots, Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles));
        AddProgramFilesRoots(roots, Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86));

        var found = new List<string>();
        foreach (string root in roots.Where(Directory.Exists).Distinct(StringComparer.OrdinalIgnoreCase))
            SearchForPlugin(root, found);
        return found.Distinct(StringComparer.OrdinalIgnoreCase).ToList();
    }

    private static void AddProgramFilesRoots(List<string> roots, string programFiles)
    {
        if (String.IsNullOrWhiteSpace(programFiles)) return;
        roots.Add(Path.Combine(programFiles, "Resolume Arena", "plugins"));
        roots.Add(Path.Combine(programFiles, "Resolume Avenue", "plugins"));
    }

    private static void SearchForPlugin(string root, List<string> found)
    {
        var pending = new Stack<string>();
        pending.Push(root);
        while (pending.Count > 0)
        {
            string current = pending.Pop();
            try
            {
                string plugin = Path.Combine(current, PluginFileName);
                if (File.Exists(plugin)) found.Add(current);
                foreach (string child in Directory.GetDirectories(current))
                {
                    try
                    {
                        if ((File.GetAttributes(child) & FileAttributes.ReparsePoint) == 0)
                            pending.Push(child);
                    }
                    catch (IOException) { }
                    catch (UnauthorizedAccessException) { }
                    catch (SecurityException) { }
                }
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
            catch (SecurityException) { }
        }
    }

    private static bool IsArenaRunning()
    {
        return Process.GetProcessesByName("Arena").Length > 0;
    }

    private static bool RequestElevation(List<string> targets)
    {
        if (elevatedRelaunch) return false;
        try
        {
            string encodedTargets = Convert.ToBase64String(System.Text.Encoding.Unicode.GetBytes(String.Join("\n", targets)));
            var start = new ProcessStartInfo
            {
                FileName = Application.ExecutablePath,
                Arguments = "/elevated /targets:" + encodedTargets,
                UseShellExecute = true,
                Verb = "runas"
            };
            Process.Start(start);
            return true;
        }
        catch (System.ComponentModel.Win32Exception) { return false; }
    }

    private static void TryDeleteDirectory(string path)
    {
        if (String.IsNullOrWhiteSpace(path)) return;
        try
        {
            string tempRoot = Path.GetFullPath(Path.GetTempPath()).TrimEnd(Path.DirectorySeparatorChar) + Path.DirectorySeparatorChar;
            string fullPath = Path.GetFullPath(path);
            if (fullPath.StartsWith(tempRoot, StringComparison.OrdinalIgnoreCase) && Directory.Exists(fullPath))
                Directory.Delete(fullPath, true);
        }
        catch { }
    }

    private sealed class InstallerForm : Form
    {
        private readonly string payload;
        private readonly string defaultFolder;
        private readonly List<string> existing;
        private readonly List<string> restoredTargets;
        private readonly List<string> additional = new List<string>();
        private readonly ListBox locations = new ListBox();
        private readonly Label status = new Label();

        internal InstallerForm(string payload, List<string> existing, string defaultFolder, List<string> restoredTargets)
        {
            this.payload = payload;
            this.existing = existing;
            this.defaultFolder = defaultFolder;
            this.restoredTargets = restoredTargets;

            Text = "Instalador do OpenDeck";
            Width = 700;
            Height = 440;
            MinimumSize = new System.Drawing.Size(620, 380);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = false;

            var intro = new Label
            {
                Left = 18, Top = 18, Width = 646, Height = 52,
                Text = restoredTargets != null
                    ? "Confirme a instalação nas pastas selecionadas."
                    : existing.Count > 0
                        ? "Instalações existentes do OpenDeck serão substituídas pelos arquivos desta versão."
                        : "O OpenDeck será instalado na pasta padrão de efeitos extras do Resolume."
            };
            Controls.Add(intro);

            var heading = new Label
            {
                Left = 18, Top = 78, Width = 646, Height = 22,
                Text = restoredTargets != null ? "Pasta(s) selecionada(s):" : existing.Count > 0 ? "Instalação(ões) encontrada(s):" : "Pasta de instalação:"
            };
            Controls.Add(heading);

            locations.Left = 18;
            locations.Top = 104;
            locations.Width = 646;
            locations.Height = 195;
            locations.HorizontalScrollbar = true;
            Controls.Add(locations);
            if (restoredTargets != null)
                foreach (string folder in restoredTargets) locations.Items.Add(folder);
            else if (existing.Count > 0)
                foreach (string folder in existing) locations.Items.Add(folder);
            else
                locations.Items.Add(defaultFolder);

            var browse = new Button { Left = 18, Top = 312, Width = 190, Height = 32, Text = "Escolher outra pasta..." };
            browse.Click += ChooseFolder;
            Controls.Add(browse);

            status.Left = 220;
            status.Top = 312;
            status.Width = 444;
            status.Height = 36;
            status.Text = restoredTargets != null
                ? "O instalador foi reiniciado com permissão de administrador."
                : existing.Count > 0
                    ? "Todas as instalações encontradas serão atualizadas."
                    : "Você pode selecionar sua pasta FFGL personalizada.";
            Controls.Add(status);

            var cancel = new Button { Left = 474, Top = 357, Width = 90, Height = 30, Text = "Cancelar", DialogResult = DialogResult.None };
            cancel.Click += delegate
            {
                DialogResult = DialogResult.Cancel;
                Close();
            };
            Controls.Add(cancel);
            var install = new Button { Left = 574, Top = 357, Width = 90, Height = 30, Text = "Instalar", DialogResult = DialogResult.None };
            install.Click += Install;
            Controls.Add(install);
            CancelButton = cancel;
            AcceptButton = install;
        }

        private void ChooseFolder(object sender, EventArgs e)
        {
            using (var picker = new FolderBrowserDialog())
            {
                picker.Description = "Selecione a pasta FFGL do Resolume para instalar o OpenDeck.";
                picker.ShowNewFolderButton = true;
                picker.SelectedPath = Directory.Exists(defaultFolder) ? defaultFolder : Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
                if (picker.ShowDialog(this) != DialogResult.OK) return;
                if (!additional.Contains(picker.SelectedPath, StringComparer.OrdinalIgnoreCase))
                    additional.Add(picker.SelectedPath);
                locations.Items.Clear();
                foreach (string folder in CurrentTargets().Concat(additional).Distinct(StringComparer.OrdinalIgnoreCase))
                    locations.Items.Add(folder);
                if (CurrentTargets().Count == 0 && additional.Count == 0) locations.Items.Add(defaultFolder);
                status.Text = "As pastas mostradas acima receberão os arquivos do OpenDeck.";
            }
        }

        private void Install(object sender, EventArgs e)
        {
            if (IsArenaRunning())
            {
                MessageBox.Show(this, "Feche o Resolume Arena e execute o instalador novamente para que a DLL possa ser substituída.",
                    "Feche o Resolume Arena", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            var targets = CurrentTargets().Concat(additional).Distinct(StringComparer.OrdinalIgnoreCase).ToList();
            if (targets.Count == 0) targets.Add(defaultFolder);

            try
            {
                Cursor = Cursors.WaitCursor;
                Enabled = false;
                status.Text = "Instalando e substituindo arquivos...";
                Refresh();
                foreach (string target in targets)
                {
                    Directory.CreateDirectory(target);
                    foreach (string source in Directory.GetFiles(payload, "*", SearchOption.TopDirectoryOnly))
                        File.Copy(source, Path.Combine(target, Path.GetFileName(source)), true);
                }
                MessageBox.Show(this, "O OpenDeck foi instalado ou atualizado com sucesso.\r\n\r\n" + String.Join("\r\n", targets),
                    "OpenDeck instalado", MessageBoxButtons.OK, MessageBoxIcon.Information);
                DialogResult = DialogResult.OK;
                Close();
            }
            catch (UnauthorizedAccessException ex)
            {
                if (RequestElevation(targets))
                {
                    DialogResult = DialogResult.Cancel;
                    Close();
                    return;
                }
                ShowFailure("O Windows negou acesso à pasta de instalação. Se você cancelou a solicitação de administrador, execute o instalador novamente.", ex);
            }
            catch (Exception ex)
            {
                ShowFailure("Não foi possível concluir a instalação. Feche o Resolume Arena e confira as permissões da pasta selecionada.", ex);
            }
            finally
            {
                Cursor = Cursors.Default;
                Enabled = true;
            }
        }

        private void ShowFailure(string message, Exception ex)
        {
            status.Text = "A instalação não foi concluída.";
            MessageBox.Show(this, message + "\r\n\r\n" + ex.Message,
                "Falha na instalação", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }

        private List<string> CurrentTargets()
        {
            return restoredTargets ?? existing;
        }
    }
}
