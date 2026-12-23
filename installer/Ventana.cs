using System;
using System.IO;
using System.Windows.Forms;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Threading;
using System.Reflection;
using System.Linq;
[assembly:AssemblyTitle("Nexo BO1")]
[assembly:AssemblyDescription("Nexo BO1 - Network Preview")]
[assembly:AssemblyProduct("Nexo BO1")]
[assembly:AssemblyVersion("1.3.2.0")]
[assembly:AssemblyFileVersion("1.3.2.0")]
namespace Nexo {
internal sealed partial class Ventana : PanelForm {
    readonly ComboBox choice=new ComboBox(), language=new ComboBox();
    readonly Label version,heading,locale,summary;
    readonly TextBox status,detail;
    readonly Button find,browse,install,undo,close,turn;
    readonly ProgressBar progress=new ProgressBar();
    bool busy,searching,dx;
    volatile bool stop;
    Plan target;
    Msg headline=new Msg("Find"), notes=new Msg("Hint"), current=new Msg("Looking");
    string action="Install";

    internal Ventana(bool autoScan=true):base(792,530){
        StartPosition=FormStartPosition.CenterScreen;
        ShowInTaskbar=MinimizeBox=ShowIcon=true;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        Caption("NEXO",25,10,156,60,44,Color.White,true);
        Caption("BO1",169,10,140,60,44,Amber,true);
        version=Caption("",30,74,536,25,13,Muted,true);
        heading=Caption("",29,124,395,33,20,Color.White,true);
        locale=Caption("",423,126,121,24,15,Muted,true);
        locale.TextAlign=ContentAlignment.MiddleRight;
        language.DropDownStyle=ComboBoxStyle.DropDownList;
        language.SetBounds(554,125,206,30);language.IntegralHeight=false;language.DropDownHeight=350;
        foreach(string code in Languages.Codes)language.Items.Add(Languages.Native(code));
        language.SelectedIndex=Array.IndexOf(Languages.Codes,Languages.Code);
        language.SelectedIndexChanged+=(s,e)=>{
            Languages.Code=Languages.Codes[language.SelectedIndex];
            Render();
        };
        Controls.Add(language);
        choice.DropDownStyle=ComboBoxStyle.DropDownList;choice.DropDownWidth=850;
        choice.SetBounds(32,170,728,32);
        choice.SelectedIndexChanged+=(s,e)=>{if(!busy)Check();};Controls.Add(choice);
        browse=ButtonAt("Browse",32,213,235,(s,e)=>Choose());
        find=ButtonAt("Scan",277,213,235,(s,e)=>{
            if(searching){stop=true;ShowProgress(new Msg("Stopping"));find.Enabled=false;}
            else Scan(true);
        });
        summary=Caption("",29,275,733,32,18,Amber,true);
        detail=Readout(32,311,728,52);detail.ForeColor=Muted;
        status=Readout(32,367,728,58);
        progress.SetBounds(32,436,728,4);progress.Visible=false;Controls.Add(progress);
        undo=ButtonAt("Restore",32,460,187,(s,e)=>Perform(true));
        turn=ButtonAt("Turn",231,460,139,(s,e)=>{
            using(var dialog=new TurnSettings())dialog.ShowDialog(this);
        });
        close=ButtonAt("Close",382,460,166,(s,e)=>Close());
        install=ButtonAt("Install",560,460,200,(s,e)=>Perform(false),true);
        install.Enabled=undo.Enabled=false;
        FormClosing+=(s,e)=>{if(busy){stop=true;e.Cancel=true;}};
        if(autoScan)Shown+=(s,e)=>Scan(false);
        Render();
    }
    void Render(){
        SuspendLayout();
        Text=T("Title");
        version.Text="CALL OF DUTY  /  BLACK OPS      +      "+
            new Msg("Version",typeof(Ventana).Assembly.GetName().Version.ToString(3));
        heading.Text=T("Game");
        language.AccessibleName=locale.Text=T("Language");
        choice.AccessibleName=T("Exe");progress.AccessibleName=status.AccessibleName=T("Progress");
        browse.Text=T("Browse");find.Text=T(searching?"Stop":"Scan");
        undo.Text=T("Restore");close.Text=T("Close");install.Text=T(action);
        summary.Text=headline.ToString();
        Display(detail,notes==null?target.Root:notes.ToString());
        Display(status,current.ToString());
        ResumeLayout();
    }
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);
        var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
        using(var p=new Pen(Color.FromArgb(63,69,76)))g.DrawLine(p,32,109,760,109);
        using(var p=new Pen(Amber,2))g.DrawLine(p,32,109,109,109);
        for(int i=0;i<32;i++)using(var p=new Pen(Color.FromArgb(18+i*6,Amber),3)){
            int x=544+6*i;g.DrawLine(p,x,84,x+29,25);
        }
    }
    void Lock(bool value){
        busy=value;progress.Visible=value;progress.Style=value?ProgressBarStyle.Marquee:ProgressBarStyle.Blocks;
        choice.Enabled=browse.Enabled=turn.Enabled=!value;install.Enabled=undo.Enabled=false;
        find.Enabled=!value||searching;
    }
    void ShowProgress(Msg message){current=message;Display(status,current.ToString());}
    void Say(Msg message){
        BeginInvoke(new Action(()=>{if(!searching||!stop)ShowProgress(message);}));
    }
    void Work(Func<Action> job){
        Lock(true);Render();
        ThreadPool.QueueUserWorkItem(_=>{
            Action done;
            try{done=job();}catch(Exception ex){
                var reason=Msg.Reason(ex);
                done=()=>{current=reason;headline=new Msg("Interrupted");notes=new Msg("Retry");};
            }
            BeginInvoke(new Action(()=>{searching=false;Lock(false);done();Render();}));
        });
    }
    void Scan(bool deep){
        stop=false;searching=true;action="Install";
        current=new Msg("Looking");headline=new Msg("Find");notes=new Msg("Hint");
        var previous=choice.Items.Cast<string>().ToList();
        Work(()=>{
            var paths=Disco.Buscar(deep,Say,()=>stop);
            if(!deep&&paths.Count==0&&!stop)paths=Disco.Buscar(true,Say,()=>stop);
            return ()=>{
                busy=true;choice.Items.Clear();
                foreach(var v in previous.Concat(paths).Distinct(StringComparer.OrdinalIgnoreCase))choice.Items.Add(v);
                busy=false;
                if(stop){current=new Msg("Stopped");return;}
                if(choice.Items.Count==0){current=new Msg("Missing");return;}
                if(choice.Items.Count>1){current=new Msg("Several");return;}
                choice.SelectedIndex=0;
            };
        });
    }
    void Choose(){
        using(var d=new GamePicker(choice.SelectedItem as string)){
            if(d.ShowDialog(this)!=DialogResult.OK)return;
            if(!choice.Items.Contains(d.FileName))choice.Items.Add(d.FileName);
            if(choice.SelectedItem as string==d.FileName)Check();else choice.SelectedItem=d.FileName;
        }
    }
    void CheckedFiles(int pending,bool restore,Msg message){
        bool ready=pending==0&&!dx;
        headline=ready?new Msg("Ready"):new Msg("Pending",pending);
        notes=target.Steam?new Msg("SteamLaunch"):new Msg("Preserve",Path.GetFileName(target.Exe));
        current=message??new Msg(dx?"DirectX":pending>0?(target.Steam?"SteamKeep":"Backup"):"Match");
        undo.Enabled=restore;install.Enabled=!ready;
        action=ready?"Verified":restore?"Repair":"Install";
    }
    void Check(Msg message=null){
        if(choice.SelectedItem==null)return;
        string path=choice.SelectedItem.ToString();
        target=new Plan(path,Say);current=new Msg("CheckingFiles");
        headline=new Msg("Checking",Path.GetFileName(path));notes=null;action="Install";
        Work(()=>{
            bool restore=target.Latest()!=null;
            int pending;
            try{pending=target.Check(out dx);}catch(Exception err){
                var why=Msg.Reason(err);
                return ()=>{headline=new Msg("Invalid");current=why;undo.Enabled=restore;};
            }
            return ()=>CheckedFiles(pending,restore,message);
        });
    }
    void Perform(bool restore){
        using(var prompt=new Confirmation(target.Launcher,restore,dx,target.Steam))
            if(prompt.ShowDialog(this)!=DialogResult.OK)return;
        current=new Msg("Preparing");
        Work(()=>{var msg=target.Run(restore,dx);return ()=>Check(msg);});
    }
    [STAThread]static void Main(){
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new Ventana());
    }
}
}
