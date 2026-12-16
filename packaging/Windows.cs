using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Windows.Forms;

[assembly: AssemblyTitle("Projeto XY")]
[assembly: AssemblyProduct("Projeto XY")]
[assembly: AssemblyVersion("VERSION_NUMBER.0")]

internal static class ProjetoXY
{
    const string Version = "VERSION_NUMBER";
    [STAThread]
    static int Main(string[] args)
    {
        try {
#if INSTALLER
            if (args.Length == 2 && args[0] == "--extrair") {
                Install(Path.GetFullPath(args[1]));
                return 0;
            }
            if (args.Length != 0) return 2;
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            string target = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                                         "Programs", "ProjetoXY", Version);
            using (var window = new Form()) {
                window.Text = "Instalar Projeto XY";
                window.StartPosition = FormStartPosition.CenterScreen;
                window.FormBorderStyle = FormBorderStyle.FixedDialog;
                window.MaximizeBox = false;
                window.AutoScaleMode = AutoScaleMode.Dpi;
                window.AutoScaleDimensions = new SizeF(96,96);
                window.ClientSize = new Size(548,345);
                window.BackColor = Color.FromArgb(18,32,33);
                window.ForeColor = Color.FromArgb(225,242,237);
                window.Font = new Font("Segoe UI",10);
                var mint = Color.FromArgb(122,235,192);
                window.Controls.Add(new Label { Text="PROJETO XY    /    "+Version, ForeColor=mint,
                    Bounds=new Rectangle(26,22,493,24) });
                window.Controls.Add(new Label { Text="Instalação para Windows", Font=new Font("Segoe UI",20,FontStyle.Bold),
                    Bounds=new Rectangle(25,51,498,51) });
                window.Controls.Add(new Label { Text="Inclui o jogo, o Godot e as bibliotecas necessárias. Funciona sem internet e instala apenas para o seu usuário.",
                    Bounds=new Rectangle(27,110,493,51) });
                var location = new Label { Text=target, ForeColor=Color.FromArgb(181,206,200),
                    Bounds=new Rectangle(27,164,493,54), AutoEllipsis=true };
                window.Controls.Add(location);
                var status = new Label { Text="Será criado um atalho no menu Iniciar. Seus mundos serão preservados.",
                    Bounds=new Rectangle(27,218,490,54) };
                window.Controls.Add(status);
                var install = new Button { Text="Instalar", BackColor=mint, ForeColor=window.BackColor,
                    FlatStyle=FlatStyle.Flat, Bounds=new Rectangle(320,281,198,40) };
                var cancel = new Button { Text="Cancelar", FlatStyle=FlatStyle.Flat,
                    Bounds=new Rectangle(170,281,132,40), DialogResult=DialogResult.Cancel };
                window.Controls.AddRange(new Control[] { cancel,install });
                window.AcceptButton=install;
                window.CancelButton=cancel;
                bool done=false;
                install.Click += delegate {
                    if (done) {
                        Process.Start(Path.Combine(target,"ProjetoXY.exe"));
                        window.Close();
                        return;
                    }
                    install.Enabled=cancel.Enabled=false;
                    status.Text="Verificando e instalando os arquivos…";
                    window.Refresh();
                    try {
                        Install(target);
                        done=true;
                        install.Text="Abrir Projeto XY";
                        cancel.Text="Fechar";
                        status.Text="Instalação concluída. Abra o Projeto XY pelo menu Iniciar.";
                        try { Shortcut(target); }
                        catch (Exception) { status.Text="Instalação concluída. Não foi possível criar o atalho. Abra ProjetoXY.exe na pasta acima."; }
                    } catch(Exception ex) {
                        MessageBox.Show(window, ex.Message, "Instalação interrompida", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        status.Text="Verifique o espaço disponível e a pasta de destino.";
                    } finally { install.Enabled=cancel.Enabled=true; }
                };
                Application.Run(window);
                return done ? 0 : 1;
            }
#else
            var root = AppDomain.CurrentDomain.BaseDirectory;
            var start = new ProcessStartInfo(Path.Combine(root, "runtime", "Godot.exe"),
                "--path \"" + Path.Combine(root, "game") + "\"");
            start.UseShellExecute=false;
            start.WorkingDirectory=root;
            using(var game=Process.Start(start)) { game.WaitForExit(); return game.ExitCode; }
#endif
        } catch(Exception error) {
            if(args.Length==0) MessageBox.Show(error.Message,"Projeto XY",MessageBoxButtons.OK,MessageBoxIcon.Error);
            return 1;
        }
    }
#if INSTALLER
    static void Shortcut(string target)
    {
        string link=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs),"Projeto XY "+Version+".lnk");
        dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
        dynamic shortcut=shell.CreateShortcut(link);
        var launcher=Path.Combine(target,"ProjetoXY.exe");
        if(File.Exists(link) && !String.Equals(shortcut.TargetPath,launcher,StringComparison.OrdinalIgnoreCase))
            throw new IOException("Atalho existente.");
        shortcut.TargetPath=launcher;
        shortcut.WorkingDirectory=target;
        shortcut.IconLocation=Path.Combine(target,"runtime","Godot.exe")+",0";
        shortcut.Save();
    }

    static string Hash(Stream stream)
    {
        using(var sha=SHA256.Create()) return BitConverter.ToString(sha.ComputeHash(stream));
    }

    static void Install(string target)
    {
        if(!Environment.Is64BitOperatingSystem) throw new PlatformNotSupportedException("Use o Windows de 64 bits.");
        string parent=Path.GetDirectoryName(target);
        if(String.IsNullOrEmpty(parent) || File.Exists(target)) throw new IOException("Pasta de destino inválida.");
        Directory.CreateDirectory(parent);
        string stage=Path.Combine(parent,".xy-"+Guid.NewGuid().ToString("N"));
        bool existing=Directory.Exists(target);
        try {
            using(var payload=Assembly.GetExecutingAssembly().GetManifestResourceStream("XY.zip")) {
                if(Hash(payload)!="PAYLOAD_SHA") throw new InvalidDataException("Instalador danificado. Baixe outra cópia.");
                payload.Position=0;
                using(var archive=new ZipArchive(payload,ZipArchiveMode.Read)) {
                    var folder=existing ? target : stage;
                    foreach(var entry in archive.Entries) {
                        string path=Path.GetFullPath(Path.Combine(folder,entry.FullName));
                        if(!path.StartsWith(folder+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))
                            throw new InvalidDataException("Caminho inválido.");
                        if(entry.Name.Length==0) continue;
                        if(existing) {
                            if(!File.Exists(path) || (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)
                                throw new IOException("A pasta já existe e tem conteúdo diferente. Renomeie a pasta para preservá-la antes de reinstalar.");
                            using(var original=entry.Open())
                            using(var installed=File.OpenRead(path))
                                if(Hash(original)!=Hash(installed)) throw new IOException("Arquivos locais modificados. Renomeie a pasta antes de reinstalar.");
                        } else {
                            Directory.CreateDirectory(Path.GetDirectoryName(path));
                            using(var src=entry.Open())
                            using(var dst=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)) src.CopyTo(dst);
                        }
                    }
                }
            }
            if(!existing) Directory.Move(stage,target);
        } finally {
            // Only the randomly named staging folder created by this run is disposable.
            if(Directory.Exists(stage) && (File.GetAttributes(stage)&FileAttributes.ReparsePoint)==0)
                Directory.Delete(stage,true);
        }
    }
#endif
}
