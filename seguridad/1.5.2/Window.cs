using System;
using System.Diagnostics;
using System.IO;
using System.Drawing;
using System.Reflection;
using System.Linq;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.ComponentModel;

[assembly: AssemblyTitle("PVLSE 1.5.2 - Reparación de seguridad")]
[assembly: AssemblyVersion("1.5.2.0")]
[assembly: AssemblyFileVersion("1.5.2.0")]
[assembly: AssemblyProduct("PVLSE")]
[assembly: AssemblyCompany("Peerk")]

namespace Pvlse {
internal sealed class Window:Form {
    static readonly Color Ink=Color.FromArgb(16,17,19), Paper=Color.FromArgb(239,240,235), Signal=Color.FromArgb(255,87,52);
    static readonly Color Panel=Color.FromArgb(34,36,39),Grey=Color.FromArgb(183,188,191);
    readonly TextBox root=new TextBox(),journal=new TextBox();
    readonly CheckBox full=new CheckBox(),only=new CheckBox();
    readonly Label state=new Label();
    readonly Button choose=new Button(),extra=new Button(),go=new Button(),security=new Button();
    bool busy;
    Repair pending;
    string folder;
    static Font F(float size,bool bold=false,bool mono=false) {
       return new Font(mono?"Consolas":"Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Point);
    }
    void Put(Control c,int x,int y,int w,int h,string t){
       c.SetBounds(x,y,w,h);c.Text=t;c.ForeColor=Paper;c.BackColor=Ink;c.Font=F(10);Controls.Add(c);
    }
    Label L(int x,int y,int w,int h,string text,float size,Color color,bool bold=false,bool mono=false){
       var l=new Label();Put(l,x,y,w,h,text);l.Font=F(size,bold,mono);l.ForeColor=color;return l;
    }
    void B(Button b,int x,int y,int w,int h,string t,bool hot=false) {
       Put(b,x,y,w,h,t);b.FlatStyle=FlatStyle.Flat;b.FlatAppearance.BorderSize=0;
       b.Font=F(10,true);b.BackColor=hot?Signal:Panel;b.ForeColor=hot?Ink:Paper;b.Cursor=Cursors.Hand;
    }
    public Window() {
       AutoScaleMode=AutoScaleMode.None;Text="PVLSE 1.5.2  /  Reparación de seguridad";BackColor=Ink;
       ClientSize=new Size(714,620);FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
       StartPosition=FormStartPosition.CenterScreen;
       using(var process=Process.GetCurrentProcess())Icon=Icon.ExtractAssociatedIcon(process.MainModule.FileName);
       L(22,11,245,48,"PVLSE",27,Paper,true);
       L(510,26,178,28,"1.5.2   /   WIN x64",11,Signal,true,true);
       var rule=L(26,65,662,3,"",1,Signal);rule.BackColor=Signal;
       L(22,81,667,37,"Reparación de seguridad",18,Paper,true);
       L(24,127,670,52,"Cierra PVLSE. Se revisará el equipo con Microsoft Defender y se restaurará el motor 1.5. Los cambios de audio y zoom de la versión 1.5.1 quedarán fuera.",10.5f,Grey);
       L(24,183,660,22,"01   /   CARPETA DE INSTALACIÓN",10,Signal,true,true);
       Put(root,26,213,527,33,Files.Locate());root.AccessibleName="Carpeta de instalación";root.BorderStyle=BorderStyle.FixedSingle;
       root.BackColor=Panel;root.Font=F(11);root.ReadOnly=true;
       B(choose,566,209,122,34,"Elegir carpeta");
       choose.Click+=(s,e)=>{var p=Browse("Selecciona la carpeta de instalación de PVLSE");if(p!=null){root.Text=p;only.Checked=false;}};
       Put(only,26,250,660,26,"Solo analizar el equipo y retirar el actualizador descargado. No cambiar el motor.");
       only.CheckedChanged+=(s,e)=>{root.Enabled=choose.Enabled=!only.Checked;go.Text=only.Checked?"Analizar equipo":"Analizar y reparar";};
       only.Checked=root.Text.Length==0;
       L(24,292,660,22,"02   /   MICROSOFT DEFENDER",10,Signal,true,true);
       Put(full,26,317,663,26,"Examen completo del equipo en lugar del rápido. Puede durar varias horas.");
       L(24,353,478,42,"Se buscan copias de la 1.5.1 en Descargas y Escritorio. Puedes incluir otra carpeta.",10,Grey);
       B(extra,503,351,185,34,"Añadir carpeta");
       extra.Click+=(s,e)=>{var p=Browse("Carpeta adicional donde buscar el actualizador");if(p!=null){folder=p;Log("Carpeta adicional: "+p);extra.Text="Cambiar carpeta";}};
       Put(journal,26,402,662,115,"");journal.Multiline=true;journal.AutoSize=false;journal.Height=115;
       journal.BackColor=Panel;journal.ForeColor=Paper;journal.Font=F(9,false,true);journal.BorderStyle=BorderStyle.None;
       journal.ReadOnly=true;journal.ScrollBars=ScrollBars.Vertical;journal.AccessibleName="Registro de comprobaciones";
       Put(state,24,524,671,24,"Listo para comprobar");state.Font=F(10,true);state.ForeColor=Grey;
       B(security,26,555,230,45,"Seguridad de Windows");B(go,328,555,360,45,only.Checked?"Analizar equipo":"Analizar y reparar",true);
       security.Click+=(s,e)=>{try {Process.Start(new ProcessStartInfo("windowsdefender://threat"){UseShellExecute=true});}
          catch {MessageBox.Show("Abre Seguridad de Windows y consulta el historial de protección.");}};
       go.Click+=Run;
       FormClosing+=(s,e)=>{if(busy && e.CloseReason==CloseReason.UserClosing){e.Cancel=true;if(pending!=null){pending.Stop=true;state.Text="Se cancelará al finalizar el examen en curso.";}}};
       Log("Windows puede pedir permiso para abrir Microsoft Defender.");
       Log("Si has instalado la 1.5.1, elige la carpeta de PVLSE.");
       if(root.Text.Length==0)Log("No se ha localizado automáticamente el DAW.");
    }
    string Browse(string title) {
       using(var d=new FolderBrowserDialog{Description=title,ShowNewFolderButton=false})
           return d.ShowDialog(this)==DialogResult.OK?d.SelectedPath:null;
    }
    void Log(string text){
       if(InvokeRequired){BeginInvoke(new Action<string>(Log),text);return;}
       journal.AppendText("  "+text+Environment.NewLine);
    }
    void Lock(bool val){
       busy=val;go.Enabled=full.Enabled=only.Enabled=extra.Enabled=!val;choose.Enabled=!val&&!only.Checked;
       UseWaitCursor=val;
    }
    async void Run(object sender,EventArgs e) {
       if(busy)return;
       Lock(true);journal.Clear();state.Text="Comprobando archivos…";state.ForeColor=Grey;
       try{
          var work=pending=new Repair{Root=only.Checked?null:root.Text,Full=full.Checked,Log=Log,
            Source=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Motor_1.5","PVLSE.exe")};
          if(!only.Checked && String.IsNullOrWhiteSpace(work.Root))throw new IOException("Selecciona la carpeta del DAW.");
          var folders=Files.Folders(work.Root,folder);
          await Task.Run(()=>work.Preflight(folders));
          work.CheckStop();
          string plan=(work.ScanOnly?"No se modificará el DAW.":work.AtStart==Files.Original?"Se conservará el motor oficial 1.5.":"Se restaurará el motor 1.5 en "+work.Root+".")+
            "\n\nSe ejecutará un examen "+(work.Full?"completo":"rápido")+" y Defender aplicará sus medidas de protección."+
            (work.Matches.Count==0?"":"\n\nSe eliminarán las copias del actualizador 1.5.1 identificadas por SHA-256 ("+work.Matches.Count+"):\n"+
            String.Join("\n",work.Matches.Take(4))+(work.Matches.Count>4?"\nVer la lista completa en el registro.":""))+
            "\n\n¿Continuar?";
          if(MessageBox.Show(this,plan,"PVLSE 1.5.2",MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes){
             state.Text="Cancelado antes de iniciar la reparación.";return;
          }
          state.Text="Examen en curso. Espera al resultado de Microsoft Defender.";
          await Task.Run(()=>work.Apply(new Defender(Log)));
          state.Text=work.ScanOnly?"Análisis terminado. Comprueba el historial de protección.":"Reparación finalizada. Comprueba el historial de protección.";
          state.ForeColor=Color.FromArgb(152,226,179);
       }catch(Exception ex){
          state.Text="Proceso incompleto. Revisa el registro y Seguridad de Windows.";state.ForeColor=Signal;
          var win=ex as Win32Exception;
          if(win!=null && win.NativeErrorCode==1223)Log("Se canceló la autorización de Microsoft Defender.");
          else if(ex is UnauthorizedAccessException)Log("Acceso denegado. No se puede verificar o escribir en la ruta elegida.");
          else if(ex is System.Management.ManagementException)Log("No se pudo verificar el estado de Defender. "+ex.Message);
          else Log(ex.Message);
       }finally{pending=null;Lock(false);}
    }
    [STAThread] static void Main(){
       Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);Application.Run(new Window());
    }
}
}
