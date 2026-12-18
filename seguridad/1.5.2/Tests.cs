using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Windows.Forms;
using System.Drawing;
using System.Security.Cryptography;

namespace Pvlse {
internal class TestScan:IScanner {
    public string Fail; public bool Full; public bool Finished; public int Count;
    public Action After;
    void Step(string s){if(Fail==s)throw new IOException("Scanner: "+s);}
    public void Check(){Step("inactive");}
    public void FileScan(string p){Step("file");Count++;}
    public void SystemScan(bool full){Step("scan");Full=full;}
    public void Finish(){Step("active");Finished=true;if(After!=null)After();}
}
class Tests {
    static int checks;
    static void Check(bool ok,string name){if(!ok)throw new Exception(name);Console.WriteLine("OK "+name);checks++;}
    static void Refuses(Action a,string name){
        try{a();}catch(IOException){Check(true,name);return;}catch(OperationCanceledException){Check(true,name);return;}
        throw new Exception("No se detuvo: "+name);
    }
    static string folder;
    static Repair Work(string dir,string src) {
        return new Repair{Root=dir,Source=src,Log=delegate(string t){Console.WriteLine(t);}};
    }
    [STAThread] static void Main(string[] args) {
        folder=Directory.CreateDirectory(Path.Combine(Path.GetTempPath(),"PVLSE-test-"+Guid.NewGuid().ToString("N"))).FullName;
        try{
            string exe=Path.Combine(folder,"PVLSE.exe"), song=Path.Combine(folder,"Proyecto.pvlse"), sample=Path.Combine(folder,"voz.wav");
            string imp=Path.Combine(folder,"PVLSE_1.5.1_Actualizacion.exe"),src=Path.GetFullPath(args[0]);
            string[] dirs={folder};
            Files.Require(src,Files.Original);
            File.WriteAllText(exe,"desconocido");File.WriteAllText(song,"test song");File.WriteAllText(sample,"sample");
            using(var t=File.Create(imp))t.SetLength(Files.OldSize);
            Refuses(()=>Files.Inspect(folder),"No reemplaza un archivo desconocido");
            Check(Files.FindOld(dirs,Console.WriteLine).Count==0,"Conserva un EXE del mismo nombre y tamaño con huella distinta");
            string old=Files.Sha(exe);
            Refuses(()=>Files.Swap(src,exe,Files.OldHost,Files.Original),"Rechaza un destino modificado");
            Refuses(()=>Files.Swap(song,exe,old,Files.Original),"Rechaza un origen alterado");
            Check(Files.Sha(exe)==old,"El rechazo conserva los bytes anteriores");
            Files.Swap(src,exe,old,Files.Original);
            Check(Files.Inspect(folder)==Files.Original,"Sustitución atómica y comprobación posterior");
            var w=Work(folder,src);w.Preflight(dirs);
            string[] errors={"inactive","file","scan","active"};
            foreach(string cause in errors)Refuses(()=>w.Apply(new TestScan{Fail=cause}),"Se detiene ante "+cause);
            Check(Files.Sha(exe)==Files.Original,"La 1.5 permanece intacta");
            var scanner=new TestScan();w.Full=true;w.Apply(scanner);
            Check(scanner.Full && scanner.Count>0 && scanner.Finished,"Examen completo solicitado y confirmado");
            var only=Work(null,src);only.Preflight(dirs);scanner=new TestScan();only.Apply(scanner);
            Check(scanner.Finished&&!scanner.Full&&scanner.Count==0,"Solo análisis sin instalación");
            only.Stop=true;Refuses(()=>only.Apply(new TestScan()),"Cancelación");
            File.Delete(exe);
            Refuses(()=>Files.Inspect(folder),"No instala en carpeta vacía");
            Files.Swap(src,exe,null,Files.Original);Files.Require(exe,Files.Original);
            Check(Directory.GetFiles(folder,"PVLSE-*.exe").Length==0,"Sin temporales");
            Check(Files.Is151(Files.OldHost)&&!Files.Is151(Files.Original),"Identificación de versiones");
            if(args.Length>=3) {
                File.Copy(args[1],exe,true);
                string update=Path.Combine(folder,"Descarga (3).exe");
                File.Copy(args[2],update);
                w=Work(folder,src);w.Preflight(dirs);
                Check(w.AtStart==Files.OldHost && w.Matches.SequenceEqual(new[]{update}),"Caso real de 1.5.1 con actualización renombrada");
                foreach(string cause in errors) {
                    Refuses(()=>w.Apply(new TestScan{Fail=cause}),"1.5.1 sin cambios ante "+cause);
                    Check(Files.Sha(exe)==Files.OldHost && File.Exists(update),"Preserva originales al detenerse");
                }
                scanner=new TestScan();
                w.Apply(scanner);
                Check(!File.Exists(update)&&File.Exists(imp)&&Files.Sha(exe)==Files.Original,"Restaura 1.5 y retira solo la copia exacta");
                File.Copy(args[1],exe,true);File.Copy(args[2],update);w.Preflight(dirs);
                w.Apply(new TestScan{After=()=>{File.Delete(exe);File.Delete(update);}});
                Check(Files.Sha(exe)==Files.Original,"Defender ya retiró ambos archivos durante el análisis");
                File.Copy(args[1],exe,true);w.Preflight(dirs);
                Refuses(()=>w.Apply(new TestScan{After=()=>File.WriteAllText(exe,"otro")}),"Detecta sustitución del destino durante el examen");
                Check(File.ReadAllText(exe)=="otro","No sobrescribe el cambio");
                File.Delete(exe);
                foreach(var f in new[]{"PVLSE-FLP.exe","PVLSE-Recovery.exe"})File.Copy(Path.Combine(Path.GetDirectoryName(src),f),Path.Combine(folder,f));
                w.Preflight(dirs);w.Apply(new TestScan());Files.Require(exe,Files.Original);
                Check(true,"Restaura el motor ausente con marcadores oficiales");
            }
            Check(File.ReadAllText(song)=="test song"&&File.ReadAllText(sample)=="sample","Proyecto y audio intactos");
            if(Environment.OSVersion.Platform==PlatformID.Win32NT) {
                Application.EnableVisualStyles();
                using(var window=new Window())using(var bmp=new Bitmap(window.Width,window.Height)){
                    window.CreateControl(); window.DrawToBitmap(bmp,new Rectangle(Point.Empty,bmp.Size));
                    Check(window.Controls.OfType<Button>().Count()==4,"Interfaz de Windows");
                }
            }
            Console.WriteLine("Total: "+checks+" comprobaciones. Se usa un simulador del antivirus.");
        }finally{Directory.Delete(folder,true);}
    }
}
}
