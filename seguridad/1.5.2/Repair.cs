using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Diagnostics;
using System.Security.Cryptography;
using System.Management;
using System.ComponentModel;
using Microsoft.Win32;

namespace Pvlse {
internal static class Files {
    internal const string OldInstaller = "6f89d9c23cfa33f9a5f308260e6875996c3ccedd13bf3e47d8a1a5c03d7ac8cc";
    internal const long OldSize = 26268672;
    internal const string OldHost = "d0c4a271d4c859b9777bca76d4d9d2130ec37b770237d90c87829a2f7838e1f7";
    internal const string Original = "7563efaf45eea453f80e8896da11ff3ded3880fd5f2ca7a1777252ab64e25c63";
    internal const string Recovery = "9a116ac712ce425c6aab6f1d6740578e0b8feb4a5533e2ffa83d6e69c307e8ae";
    internal const string Flp = "4a9f5cbe434cddcd3b3e3f2e8b2e6b306888cda579143b546db342ec3158bb45";
    internal static readonly string[] Earlier = {
        "d0d3211e2f71bf7ef8b5384c75386f11261fe7a8de7c6c4e9e2d3c89d525e1e9",
        "941eed0faa0ffd6a7348693416eaaadc8d9bd284026b50d18672115ae8e42476",
        "b9029db86175737510075189b074fcd0e01327083a42c912c43a0fbee510b328",
        "4a523e4315a88ff3bf266b9cc47e5b40bda889180fc8f5647a2972cb065ca74a",
        "d1509c027ad911d5fcb582fd4020d2d8db34797941a738c3ccc58e61c1d0b0f1"
    };
    internal static bool Is151(string hash){ return hash==OldHost || Earlier.Contains(hash); }
    internal static string Local(string raw) {
        if (String.IsNullOrWhiteSpace(raw) || !Path.IsPathRooted(raw) || raw.IndexOf('"')>=0 ||
            raw.IndexOfAny(new[]{'\r','\n'})>=0 || raw.StartsWith(@"\\"))
            throw new IOException("Selecciona una ruta de disco local.");
        var p=Path.GetFullPath(raw);
        if(Environment.OSVersion.Platform==PlatformID.Win32NT) {
            if(p.Length<3 || p[1]!=':' || p.Substring(2).Contains(":") ||
               new DriveInfo(Path.GetPathRoot(p)).DriveType!=DriveType.Fixed)
                throw new IOException("Se requiere una unidad local fija.");
        }
        var part=p;
        while(!String.IsNullOrEmpty(part)) {
            try {
                if((File.GetAttributes(part) & FileAttributes.ReparsePoint)!=0)
                    throw new IOException("Se ha omitido un enlace. Usa la carpeta real de PVLSE.");
            } catch(FileNotFoundException){} catch(DirectoryNotFoundException){}
            var parent=Path.GetDirectoryName(part);
            if(parent==part) break;
            part=parent;
        }
        return p;
    }
    internal static string Sha(Stream s) {
        using(var sha=SHA256.Create()) return BitConverter.ToString(sha.ComputeHash(s)).Replace("-","").ToLowerInvariant();
    }
    internal static string Sha(string path) {
        using(var f=new FileStream(Local(path),FileMode.Open,FileAccess.Read,FileShare.Read)) return Sha(f);
    }
    internal static string ShaIfPresent(string p) {
        try {return Sha(p);} catch(FileNotFoundException){return null;} catch(DirectoryNotFoundException){return null;}
    }
    internal static void Require(string p,string hash) {
        if(ShaIfPresent(p)!=hash) throw new IOException("Falta un archivo verificado o su huella ha cambiado. Extrae de nuevo el paquete completo. Archivo: "+Path.GetFileName(p));
    }
    internal static string Inspect(string root) {
        Local(root);
        if(!Directory.Exists(root))throw new IOException("No se encuentra la carpeta de PVLSE.");
        var current=ShaIfPresent(Path.Combine(root,"PVLSE.exe"));
        if(current==Original || Is151(current)) return current;
        if(current==null && ShaIfPresent(Path.Combine(root,"PVLSE-Recovery.exe"))==Recovery &&
             ShaIfPresent(Path.Combine(root,"PVLSE-FLP.exe"))==Flp) return null;
        throw new IOException("No se reconoce esta instalación. Solo se admite PVLSE 1.5 o 1.5.1. No se sobrescribirá un archivo distinto.");
    }
    static string Reg(RegistryKey k, string name, string value){
        try { using(var sub=k.OpenSubKey(name))return sub==null?null:sub.GetValue(value) as string; }catch{return null;}
    }
    internal static string Locate() {
        var roots=new List<string>();
        foreach(var key in new[]{Registry.CurrentUser,Registry.LocalMachine})
            roots.Add(Reg(key,@"Software\Microsoft\Windows\CurrentVersion\Uninstall\PVLSE","InstallLocation"));
        foreach(var d in new[]{Environment.SpecialFolder.LocalApplicationData,Environment.SpecialFolder.ProgramFiles,Environment.SpecialFolder.ApplicationData,Environment.SpecialFolder.UserProfile})
            foreach(var sub in new[]{"PVLSE","PVLSE DAW","PVLSE 1.0","Programs/PVLSE","Programs/PVLSE 1.0","Programs/PVLSE DAW","Peerk/PVLSE","PVLSE 1.5"})
                roots.Add(Path.Combine(Environment.GetFolderPath(d),sub));
        foreach(var p in roots.Where(r=>!String.IsNullOrWhiteSpace(r))) {
            try {Local(p);if(File.Exists(Path.Combine(p,"PVLSE.exe")) || File.Exists(Path.Combine(p,"PVLSE-Recovery.exe")))return p;}catch{}
        }
        return "";
    }
    internal static List<string> FindOld(IEnumerable<string> dirs,Action<string> log) {
        var hits=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(var dir in dirs.Where(x=>!String.IsNullOrWhiteSpace(x)).Distinct(StringComparer.OrdinalIgnoreCase)) {
            try {
                var folder=Local(dir);
                if(!Directory.Exists(folder))continue;
                foreach(var f in new DirectoryInfo(folder).EnumerateFiles("*.exe",SearchOption.TopDirectoryOnly)){
                    try {
                        if((f.Attributes&FileAttributes.ReparsePoint)==0 && f.Length==OldSize && Sha(f.FullName)==OldInstaller)
                             hits.Add(f.FullName);
                    } catch(Exception){if(f.Name.IndexOf("PVLSE",StringComparison.OrdinalIgnoreCase)>=0)log("Sin acceso a "+f.Name+". Revisa el historial de Defender.");}
                }
            }catch(Exception){log("No se pudo inspeccionar "+dir+". Comprueba esa carpeta por separado.");}
        }
        return hits.ToList();
    }
    internal static List<string> Folders(string install, string extra) {
        return new List<string>{
            Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),"Downloads"),
            Reg(Registry.CurrentUser,@"Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders","{374DE290-123F-4565-9164-39C4925E467B}"),
            Path.GetFullPath(AppDomain.CurrentDomain.BaseDirectory),install,extra
        };
    }
    // Never use the executable or the recovery code contained in the withdrawn updater.
    internal static void Swap(string source,string target,string expectedOld,string expectedNew) {
        Local(target); Local(source);
        string staged=Path.Combine(Path.GetDirectoryName(target),"PVLSE-"+Guid.NewGuid().ToString("N")+".exe");
        bool created=false;
        try {
            using(var src=new FileStream(source,FileMode.Open,FileAccess.Read,FileShare.Read)) {
                if(Sha(src)!=expectedNew)throw new IOException("El motor de origen ha cambiado.");
                src.Position=0;
                using(var dst=new FileStream(staged,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
                    created=true;src.CopyTo(dst);dst.Flush(true);
                }
            }
            Require(staged,expectedNew);
            var atCommit=ShaIfPresent(target);
            if(atCommit!=expectedOld)throw new IOException("El destino cambió durante la comprobación. Repite el análisis.");
            if(atCommit==null) File.Move(staged,target);
            else File.Replace(staged,target,null);
            created=false;
            Require(target,expectedNew);
        } finally {
            if(created && File.Exists(staged))File.Delete(staged);
        }
    }
    internal static void CloseDaw() {
        foreach(var proc in Process.GetProcessesByName("PVLSE"))using(proc){
            if(!proc.HasExited)throw new IOException("Guarda el proyecto y cierra PVLSE antes de reparar.");
        }
    }
}
internal interface IScanner {
    void Check();
    void FileScan(string p);
    void SystemScan(bool full);
    void Finish();
}
internal sealed class Defender:IScanner {
    readonly Action<string> log;
    string tool;
    public Defender(Action<string> writer){log=writer;}
    static void CheckState(){
        using(var query=new ManagementObjectSearcher(@"root\Microsoft\Windows\Defender",
            "SELECT * FROM MSFT_MpComputerStatus"))
        using(var result=query.Get()){
            foreach(ManagementObject row in result)using(row){
                if(!Convert.ToBoolean(row["AntivirusEnabled"])||!Convert.ToBoolean(row["RealTimeProtectionEnabled"]))
                    throw new IOException("Defender no está activo en tiempo real. Usa el antivirus activo para revisar el equipo.");
                if(row.Properties.Cast<PropertyData>().Any(x=>x.Name=="RebootRequired" && Convert.ToBoolean(x.Value)))throw new IOException("Defender requiere un reinicio. Guarda tu trabajo y reinicia antes de continuar.");
                if(row["AntivirusSignatureAge"]==null || Convert.ToUInt32(row["AntivirusSignatureAge"])>7)
                    throw new IOException("Actualiza la inteligencia de seguridad de Defender antes de reparar.");
                return;
            }
        }
        throw new IOException("No se puede confirmar el estado de Microsoft Defender.");
    }
    public void Check(){
        if(Environment.OSVersion.Platform!=PlatformID.Win32NT || !Environment.Is64BitProcess)
            throw new PlatformNotSupportedException("Se necesita Windows de 64 bits.");
        CheckState();
        tool=Files.Local(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),"Windows Defender","MpCmdRun.exe"));
        if(!File.Exists(tool))throw new IOException("No se ha encontrado la herramienta de Microsoft Defender en Archivos de programa.");
    }
    void Scan(string args){
        var opt=new ProcessStartInfo(tool,args){UseShellExecute=true,Verb="runas",WorkingDirectory=Path.GetDirectoryName(tool)};
        using(var proc=Process.Start(opt)){
            if(proc==null)throw new IOException("No se pudo iniciar Microsoft Defender.");
            proc.WaitForExit();
            if(proc.ExitCode!=0)throw new IOException("Defender devolvió "+proc.ExitCode+". Comprueba el historial de protección antes de continuar.");
        }
    }
    public void FileScan(string p){
        log("Defender  /  "+Path.GetFileName(p));
        Scan("-Scan -ScanType 3 -File \""+Files.Local(p)+"\"");
    }
    public void SystemScan(bool full){
        log(full?"Defender  /  Examen completo del equipo. Puede tardar varias horas.":"Defender  /  Examen rápido del equipo.");
        Scan(full?"-Scan -ScanType 2":"-Scan -ScanType 1");
    }
    public void Finish(){
        CheckState();
        using(var q=new ManagementObjectSearcher(@"root\Microsoft\Windows\Defender","SELECT IsActive FROM MSFT_MpThreat"))
        using(var rows=q.Get()){
            foreach(ManagementObject item in rows)using(item){
                if(Convert.ToBoolean(item["IsActive"]))throw new IOException("Defender registra una amenaza activa. Revisa Seguridad de Windows.");
            }
        }
        log("Exámenes finalizados. Consulta el historial para ver las acciones de Defender.");
    }
}
internal sealed class Repair {
    internal string Root,Source,AtStart;
    internal List<string> Matches;
    internal bool Full;
    internal bool ScanOnly;
    internal volatile bool Stop;
    internal void CheckStop() { if(Stop)throw new OperationCanceledException("Operación cancelada. Revisa las acciones de Defender en el historial."); }
    internal Action<string> Log;
    internal void Preflight(IEnumerable<string> dirs){
        ScanOnly=String.IsNullOrWhiteSpace(Root);
        if(!ScanOnly){
            Files.CloseDaw(); AtStart=Files.Inspect(Root);
            if(AtStart!=Files.Original)Files.Require(Source,Files.Original);
            Log(AtStart==null?"Motor ausente. Se ha identificado la instalación 1.5.":AtStart==Files.Original?"Motor 1.5 identificado. Se conservará.":"Motor de la serie 1.5.1 identificado.");
        }else Log("Modo de análisis sin modificar la instalación.");
        Matches=Files.FindOld(dirs,Log);
        Log("Copias verificadas del actualizador retirado: "+Matches.Count);
        foreach(var file in Matches)Log(file);
    }
    internal void Apply(IScanner scan){
        CheckStop();scan.Check();
        string host=ScanOnly?null:Path.Combine(Root,"PVLSE.exe");
        if(!ScanOnly){
            Files.CloseDaw();
            if(Files.Inspect(Root)!=AtStart)throw new IOException("La instalación ha cambiado. Vuelve a comprobarla.");
            if(AtStart!=Files.Original){Files.Require(Source,Files.Original);scan.FileScan(Source);Files.Require(Source,Files.Original);}
            CheckStop();if(AtStart!=null && File.Exists(host))scan.FileScan(host);
        }
        foreach(string f in Matches){CheckStop();if(Files.ShaIfPresent(f)==Files.OldInstaller)scan.FileScan(f);}
        CheckStop();scan.SystemScan(Full);
        scan.Finish();CheckStop();
        if(!ScanOnly){
            Files.CloseDaw();
            var now=Files.ShaIfPresent(host);
            if(now!=AtStart && now!=null)throw new IOException("Se ha detectado otro motor. No se sobrescribirá.");
            if(AtStart==Files.Original)Files.Require(host,Files.Original);
            else {
                Files.Swap(Source,host,now,Files.Original);
                Log("Motor oficial 1.5 restaurado y verificado.");
            }
        }
        foreach(string f in Matches){
            var sha=Files.ShaIfPresent(f);
            if(sha==null){Log("El actualizador ya no está en su ruta. Consulta el historial.");continue;}
            if(sha!=Files.OldInstaller)throw new IOException("El archivo ha cambiado y se conserva: "+f);
            File.Delete(f);
            Log("Retirada la copia exacta del actualizador 1.5.1: "+f);
        }
        if(!ScanOnly)Files.Require(host,Files.Original);
        Log(ScanOnly?"Análisis terminado. No se ha actualizado ningún DAW.":"Reparación 1.5.2 terminada. Motor instalado: PVLSE 1.5.");
    }
}
}
