using System;
using System.IO;
using System.Windows.Forms;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Collections.Generic;
using System.Threading;
using System.Reflection;
using System.Linq;
[assembly:AssemblyTitle("Nexo BO1")]
[assembly:AssemblyDescription("Instalador local de Nexo BO1")]
[assembly:AssemblyProduct("Nexo BO1")]
[assembly:AssemblyVersion("1.0.1.0")]
[assembly:AssemblyFileVersion("1.0.1.0")]
namespace Nexo {
internal sealed class Ventana : Form {
    readonly Color amber=Color.FromArgb(255,176,57), muted=Color.FromArgb(182,191,200);
    readonly ComboBox choice=new ComboBox();
    readonly Label status,summary,detail;
    readonly Button find,browse,install,undo;
    readonly ProgressBar progress=new ProgressBar();
    bool busy,searching;
    volatile bool stop;
    bool dx;
    int pending;
    Plan target;
    Label L(string t,int x,int y,int w,int h,float size,Color c,bool bold=false){
        var l=new Label{Text=t,ForeColor=c,BackColor=Color.Transparent,Font=new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular),
            AutoEllipsis=true,UseMnemonic=false};
        l.SetBounds(x,y,w,h);Controls.Add(l);return l;
    }
    Button B(string t,int x,int y,int w,EventHandler click,bool primary=false){
        var b=new Button{Text=t,BackColor=primary?amber:Color.FromArgb(42,49,58),ForeColor=primary?Color.FromArgb(18,22,28):Color.White,
            FlatStyle=FlatStyle.Flat,Cursor=Cursors.Hand,Font=new Font("Segoe UI",10,FontStyle.Bold)};
        b.FlatAppearance.BorderSize=0;b.SetBounds(x,y,w,38);b.Click+=click;Controls.Add(b);return b;
    }
    public Ventana(){
        Text="Nexo BO1   ·   Instalador";Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        StartPosition=FormStartPosition.CenterScreen;DoubleBuffered=true;
        AutoScaleMode=AutoScaleMode.None;FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
        BackColor=Color.FromArgb(19,23,29);ClientSize=new Size(726,500);
        L("NEXO",26,12,170,61,32,Color.White,true);L("BO1",168,12,150,61,32,amber,true);
        L("CALL OF DUTY  /  BLACK OPS      +      VERSIÓN  1.0.1",32,74,500,24,9,muted,true);
        L("Instalación del juego",30,124,390,31,14,Color.White,true);
        choice.DropDownStyle=ComboBoxStyle.DropDownList;choice.Font=new Font("Segoe UI",10);choice.DropDownWidth=850;
        choice.SetBounds(32,164,660,34);choice.AccessibleName="Ejecutable del juego";
        choice.SelectedIndexChanged+=(s,e)=>{if(!busy)Check();};Controls.Add(choice);
        browse=B("Elegir ejecutable…",32,205,191,(s,e)=>Choose());
        find=B("Buscar en discos",232,205,190,(s,e)=>{if(searching){stop=true;status.Text="Terminando búsqueda…";}else Scan(true);});
        summary=L("",30,267,664,26,11,amber,true);
        detail=L("",30,298,667,55,10,muted);
        status=L("",30,359,667,47,10,Color.White);
        progress.SetBounds(32,407,660,4);Controls.Add(progress);
        undo=B("Restaurar",32,432,141,(s,e)=>Perform(true));
        B("Cerrar",383,432,115,(s,e)=>Close());
        install=B("Instalar",509,432,183,(s,e)=>Perform(false),true);
        FormClosing+=(s,e)=>{if(busy){stop=true;e.Cancel=true;}};
        Shown+=(s,e)=>Scan(false);
    }
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);
        var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
        using(var p=new Pen(Color.FromArgb(63,69,76)))g.DrawLine(p,32,109,692,109);
        using(var p=new Pen(amber,2))g.DrawLine(p,32,109,109,109);
        for(int i=0;i<32;i++)using(var p=new Pen(Color.FromArgb(18+i*6,amber),3)){
            int x=474+6*i;g.DrawLine(p,x,84,x+29,25);
        }
    }
    void Lock(bool value){
        busy=value;progress.Visible=value;progress.Style=value?ProgressBarStyle.Marquee:ProgressBarStyle.Blocks;
        choice.Enabled=browse.Enabled=!value;install.Enabled=undo.Enabled=false;
        find.Enabled=!value||searching;find.Text=searching?"Detener búsqueda":"Buscar en discos";
    }
    void Say(string t){if(!IsDisposed)BeginInvoke(new Action(()=>status.Text=t));}
    void Work(Func<Action> job){
        Lock(true);
        ThreadPool.QueueUserWorkItem(_=>{
            Action done;
            try{done=job();}catch(Exception ex){
                string msg=ex is UnauthorizedAccessException?"Windows ha denegado el acceso. Cierra el juego y ejecuta el instalador como administrador si esa carpeta lo requiere.":ex.Message;
                done=()=>{status.Text=msg;summary.Text="Operación detenida";detail.Text="Revisa el destino y vuelve a seleccionarlo para comprobarlo.";};
            }
            BeginInvoke(new Action(()=>{searching=false;Lock(false);done();}));
        });
    }
    void Scan(bool deep){
        stop=false;searching=true;status.Text="Buscando instalaciones de Black Ops…";
        summary.Text="Detección local";detail.Text="Puedes seleccionar el archivo .exe que abre el juego si tienes una copia en otra carpeta.";
        var previous=choice.Items.Cast<string>().ToList();
        Work(()=>{var paths=Disco.Buscar(deep,Say,()=>stop);
            if(!deep && paths.Count==0 && !stop)paths=Disco.Buscar(true,Say,()=>stop);
            return ()=>{
                busy=true;choice.Items.Clear();
                foreach(var v in previous.Concat(paths).Distinct(StringComparer.OrdinalIgnoreCase))choice.Items.Add(v);
                if(choice.Items.Count==1)choice.SelectedIndex=0;
                busy=false;
                if(choice.Items.Count==0){status.Text="No se encontró una instalación compatible. Elige el ejecutable principal.";return;}
                if(choice.Items.Count>1){status.Text="Se encontraron varias copias. Selecciona la que quieres actualizar.";return;}
                Check();
            };});
    }
    void Choose(){
        using(var d=new OpenFileDialog{Title="Selecciona el ejecutable principal de Black Ops",Filter="Aplicación (*.exe)|*.exe",CheckFileExists=true,RestoreDirectory=true}){
            if(d.ShowDialog(this)!=DialogResult.OK)return;
            if(!choice.Items.Contains(d.FileName))choice.Items.Add(d.FileName);
            if(choice.SelectedItem as string==d.FileName)Check();else choice.SelectedItem=d.FileName;
        }
    }
    void Check(string message=null){
        if(choice.SelectedItem==null)return;
        string path=choice.SelectedItem.ToString();
        target=new Plan(path,Say);status.Text="Comprobando juego, componentes y archivos…";
        summary.Text="Verificando "+Path.GetFileName(path);detail.Text=Path.GetDirectoryName(path);
        Work(()=>{
            bool restore=target.Latest()!=null;
            try{pending=target.Check(out dx);}catch(Exception err){
                var why=err.Message;
                return ()=>{summary.Text="No se puede instalar en este destino";status.Text=why;undo.Enabled=restore;};
            }
            return ()=>{
                summary.Text=pending==0&&!dx?"Nexo BO1 ya está instalado":pending+" archivos por instalar o actualizar";
                detail.Text="Se conserva el nombre "+Path.GetFileName(path)+" y la ruta de tus accesos directos. Las partidas y la configuración personal permanecen intactas.";
                status.Text=message??(dx?"Se instalará el componente DirectX 9 que falta. Windows puede solicitar permisos.":pending>0?"Se guardará una copia antes del primer cambio. El ejecutable se reemplazará al final.":"Todos los archivos del parche coinciden con la versión 1.0.1.");
                undo.Enabled=restore;install.Enabled=pending>0||dx;
                install.Text=pending==0&&!dx?"Verificado":restore?"Reparar":"Instalar Nexo";
            };
        });
    }
    void Perform(bool restore){
        string prompt=(restore?"¿Restaurar la versión anterior?":"¿Instalar Nexo BO1 en esta copia?")+"\n\n"+target.Exe+
            (restore?"\n\nSe conservarán las partidas actuales.":"\n\nSe reemplazará únicamente el ejecutable seleccionado y se guardará un respaldo. "+
            (dx?"También se ejecutará el instalador de DirectX de Microsoft.":""))+
            (!Disco.Candidato(target.Exe,false)?"\n\nNo se pudo reconocer el nombre original. Confirma que es el archivo principal del juego.":"");
        if(MessageBox.Show(this,prompt,"Nexo BO1",MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes)return;
        status.Text="Preparando archivos…";
        Work(()=>{var msg=target.Run(restore,dx);return ()=>Check(msg);});
    }
    [STAThread]static void Main(){
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new Ventana());
    }
}
}
