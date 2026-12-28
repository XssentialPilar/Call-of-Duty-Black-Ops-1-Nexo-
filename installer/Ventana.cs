using System;
using System.IO;
using System.Windows.Forms;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Threading;
using System.Reflection;
using System.Linq;
[assembly:AssemblyTitle("Nexo BO1")]
[assembly:AssemblyDescription("NEXO BO1 Setup")]
[assembly:AssemblyProduct("Nexo BO1")]
[assembly:AssemblyVersion("1.3.12.0")]
[assembly:AssemblyFileVersion("1.3.12.0")]
namespace Nexo {
internal sealed partial class Ventana : PanelForm {
    readonly Picker choice=new Picker(true), language=new Picker(false);
    readonly Label version,heading,locale,summary;
    readonly TextBox status,detail;
    readonly Button find,browse,install,undo,close,turn;
    readonly ProgressBar progress=new ProgressBar();
    bool busy,searching,dx;
    volatile bool stop;
    Plan target;
    Msg headline=new Msg("Find"), notes=new Msg("Hint"), current=new Msg("Looking");
    string action="Install";

    internal Ventana(bool autoScan=true):base(792,550){
        StartPosition=FormStartPosition.CenterScreen;
        ShowInTaskbar=MinimizeBox=ShowIcon=true;
        try{Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);}
        catch(ArgumentException){ShowIcon=false;}
        catch(System.ComponentModel.Win32Exception){ShowIcon=false;}
        Caption("CALL OF DUTY    /    BLACK OPS",29,15,267,24,13,Paper,true)
            .TextAlign=ContentAlignment.MiddleLeft;
        Caption("BO1",204,39,87,47,33,Amber,true).TextAlign=ContentAlignment.MiddleCenter;
        version=Caption("",29,88,246,25,14,Muted,true);
        version.TextAlign=ContentAlignment.MiddleLeft;
        heading=Caption("",42,137,718,32,20,Paper,true);
        heading.TextAlign=ContentAlignment.MiddleLeft;
        locale=Caption("",587,26,173,25,14,Paper,true);
        locale.TextAlign=ContentAlignment.MiddleLeft;
        language.SetBounds(590,56,170,32);language.IntegralHeight=false;language.DropDownHeight=350;
        foreach(string code in Languages.Codes)language.Items.Add(Languages.Native(code));
        language.SelectedIndex=Array.IndexOf(Languages.Codes,Languages.Code);
        language.SelectedIndexChanged+=(s,e)=>{
            Languages.Code=Languages.Codes[language.SelectedIndex];
            Render();
        };
        Controls.Add(language);
        choice.DropDownWidth=850;
        choice.SetBounds(32,177,728,32);
        choice.SelectedIndexChanged+=(s,e)=>{if(!busy)Check();};Controls.Add(choice);
        browse=ButtonAt("Browse",32,219,358,(s,e)=>Choose());
        find=ButtonAt("Scan",402,219,358,(s,e)=>{
            if(searching){stop=true;ShowProgress(new Msg("Stopping"));find.Enabled=false;}
            else Scan(true);
        });
        summary=Caption("",78,286,660,33,19,Amber,true);
        summary.TextAlign=ContentAlignment.MiddleLeft;
        detail=Readout(52,328,686,44);
        status=Readout(52,388,686,62);
        if(!SystemInformation.HighContrast){
            detail.BackColor=status.BackColor=Surface;
            status.ForeColor=Muted;
        }
        progress.SetBounds(32,454,728,4);progress.Visible=false;Controls.Add(progress);
        undo=ButtonAt("Restore",32,484,187,(s,e)=>Perform(true));
        turn=ButtonAt("Turn",231,484,116,(s,e)=>{
            using(var dialog=new TurnSettings())dialog.ShowDialog(this);
        });
        close=ButtonAt("Close",385,484,152,(s,e)=>Close());
        install=ButtonAt("Install",549,484,211,(s,e)=>Perform(false),true);
        install.Enabled=undo.Enabled=false;
        FormClosing+=(s,e)=>{if(busy){stop=true;e.Cancel=true;}};
        var keys=new ToolTip();
        keys.SetToolTip(browse,T("Select")+" (Ctrl+O)");
        language.SelectedIndexChanged+=(s,e)=>keys.SetToolTip(browse,T("Select")+" (Ctrl+O)");
        Disposed+=(s,e)=>keys.Dispose();
        if(autoScan)Shown+=(s,e)=>Scan(false);
        Render();
    }
    protected override bool ProcessCmdKey(ref Message message,Keys key){
        if(!busy&&key==(Keys.Control|Keys.O)){Choose();return true;}
        return base.ProcessCmdKey(ref message,key);
    }
    // Keep the Win32 list, keyboard, accessibility and shell picker intact.
    // Paint just the field and list rows in the same palette as the game.
    sealed class Picker : ComboBox {
        readonly bool path;
        internal Picker(bool file){
            path=file;
            DropDownStyle=ComboBoxStyle.DropDownList;
            if(SystemInformation.HighContrast)return;
            DrawMode=DrawMode.OwnerDrawFixed;
            ItemHeight=26;
            FlatStyle=FlatStyle.Flat;
            BackColor=Well;ForeColor=Paper;
            SetStyle(ControlStyles.UserPaint|ControlStyles.DoubleBuffer|ControlStyles.AllPaintingInWmPaint,true);
        }
        protected override void OnGotFocus(EventArgs e){base.OnGotFocus(e);Invalidate();}
        protected override void OnLostFocus(EventArgs e){base.OnLostFocus(e);Invalidate();}
        protected override void OnSelectedIndexChanged(EventArgs e){base.OnSelectedIndexChanged(e);Invalidate();}
        protected override void OnDropDownClosed(EventArgs e){base.OnDropDownClosed(e);Invalidate();}
        protected override void OnDrawItem(DrawItemEventArgs e){
            bool focus=(e.State&DrawItemState.Selected)!=0;
            using(var b=new SolidBrush(focus?Paper:Surface))e.Graphics.FillRectangle(b,e.Bounds);
            DrawValue(e.Graphics,e.Index,e.Bounds,focus?Well:Paper);
        }
        void DrawValue(Graphics g,int index,Rectangle bounds,Color ink){
            string text=index>=0&&index<Items.Count?GetItemText(Items[index]):(path?T("Exe"):"");
            var box=Rectangle.Inflate(bounds,-Height/4,0);
            TextRenderer.DrawText(g,text,Font,box,index<0||!Enabled?Muted:ink,
                TextFormatFlags.NoPrefix|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|
                (path?TextFormatFlags.PathEllipsis:TextFormatFlags.EndEllipsis));
        }
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;
            bool focus=Focused||DroppedDown;
            g.Clear(BackColor);
            DrawValue(g,SelectedIndex,new Rectangle(0,0,Width-Height,Height),Paper);
            using(var b=new SolidBrush(focus?Amber:Surface))g.FillRectangle(b,Width-Height,0,Height,Height);
            using(var p=new Pen(focus?Amber:Rule))g.DrawRectangle(p,0,0,Width-1,Height-1);
            g.SmoothingMode=SmoothingMode.AntiAlias;
            g.TranslateTransform(Width-Height*.5f,Height*.5f);
            g.ScaleTransform(Height/32f,Height/32f);
            using(var p=new Pen(focus?Well:Enabled?Paper:Muted,1.7f))
                g.DrawLines(p,new[]{new Point(-5,-2),new Point(0,3),new Point(5,-2)});
        }
    }
    void Render(){
        SuspendLayout();
        Text=T("Title");
        version.Text=new Msg("Version",typeof(Ventana).Assembly.GetName().Version.ToString(3)).ToString();
        heading.Text=T("Game");
        language.AccessibleName=locale.Text=T("Language");
        choice.AccessibleName=T("Exe");progress.AccessibleName=status.AccessibleName=T("Progress");
        browse.Text=T("Browse");find.Text=T(searching?"Stop":"Scan");
        undo.Text=T("Restore");close.Text=T("Close");install.Text=T(action);turn.Text=T("Turn");
        detail.AccessibleName=summary.Text=headline.ToString();
        if(!SystemInformation.HighContrast)
            summary.ForeColor=Failure()?Color.FromArgb(255,144,119):
                Verified()?Color.FromArgb(129,221,180):Amber;
        Display(detail,notes==null?target.Root:notes.ToString());
        Display(status,current.ToString());
        ResumeLayout();choice.Invalidate();Invalidate();
    }
    bool Failure(){
        return !busy&&(summary.Text==T("Invalid")||summary.Text==T("Interrupted"));
    }
    bool Verified(){return !busy&&action=="Verified"&&summary.Text==T("Ready");}
    // The four letters share an optical baseline. No raster asset or
    // machine-specific display font is needed for the wordmark.
    static void Wordmark(Graphics g,Color light,Color accent){
        var state=g.Save();
        g.TranslateTransform(32,45);
        using(var ink=new SolidBrush(light))
        using(var x=new SolidBrush(accent)){
            g.FillPolygon(ink,new Point[]{new Point(0,36),new Point(0,0),new Point(9,0),
                new Point(28,22),new Point(28,0),new Point(37,0),new Point(37,36),
                new Point(28,36),new Point(9,14),new Point(9,36)});
            g.FillRectangle(ink,43,0,9,36);g.FillRectangle(ink,52,0,25,8);
            g.FillRectangle(ink,52,14,21,8);g.FillRectangle(ink,52,28,25,8);
            g.FillPolygon(x,new Point[]{new Point(80,0),new Point(92,0),new Point(102,11),
                new Point(112,0),new Point(124,0),new Point(108,18),new Point(124,36),
                new Point(112,36),new Point(102,25),new Point(92,36),new Point(80,36),new Point(96,18)});
            using(var ring=new GraphicsPath(FillMode.Alternate)){
                ring.AddPolygon(new Point[]{new Point(127,7),new Point(134,0),new Point(158,0),
                    new Point(165,7),new Point(165,29),new Point(158,36),new Point(134,36),new Point(127,29)});
                ring.AddPolygon(new Point[]{new Point(136,11),new Point(139,8),new Point(153,8),
                    new Point(156,11),new Point(156,25),new Point(153,28),new Point(139,28),new Point(136,25)});
                g.FillPath(ink,ring);
            }
        }
        g.Restore(state);
    }
    // The original 1280 x 720 MP menu capture is embedded unchanged. Sample
    // only its text-free scene and cache the composite at the actual window DPI.
    Bitmap banner;
    protected override void Dispose(bool disposing){
        if(disposing && banner!=null){banner.Dispose();banner=null;}
        base.Dispose(disposing);
    }
    void Masthead(Graphics canvas){
        int w=Px(792),h=Px(128);
        if(banner==null || banner.Width!=w || banner.Height!=h){
            if(banner!=null)banner.Dispose();
            banner=new Bitmap(w,h);
            using(var g=Graphics.FromImage(banner))
            using(var source=typeof(Ventana).Assembly.GetManifestResourceStream("setup.mp"))
            using(var image=Image.FromStream(source))
            using(var grade=new ImageAttributes()){
                Color night=Color.FromArgb(11,17,21);
                g.Clear(night);
                g.InterpolationMode=InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode=PixelOffsetMode.Half;
                grade.SetWrapMode(WrapMode.TileFlipXY);
                grade.SetColorMatrix(new ColorMatrix{Matrix00=1.1f,Matrix11=1.04f,Matrix22=.98f});
                var frame=Rectangle.FromLTRB(Px(285),0,Px(595),h);
                g.DrawImage(image,frame,544,0,714,295,GraphicsUnit.Pixel,grade);
                // Fade into a single dark surface beneath the logo and language
                // selector. Always finish each fade inside the image bounds.
                Color clear=Color.FromArgb(0,night);
                using(var shade=new LinearGradientBrush(frame,night,night,0f)){
                    shade.InterpolationColors=new ColorBlend{
                        Colors=new[]{night,night,Color.FromArgb(230,night),Color.FromArgb(22,night),
                            clear,clear,Color.FromArgb(42,night),Color.FromArgb(228,night),night,night},
                        Positions=new[]{0f,.01f,.04f,.16f,.21f,.54f,.67f,.90f,.985f,1f}
                    };
                    g.FillRectangle(shade,frame);
                }
                using(var foot=new LinearGradientBrush(frame,clear,Color.FromArgb(155,night),90f)){
                    foot.Blend=new Blend{Positions=new[]{0f,.55f,1f},Factors=new[]{0f,0f,1f}};
                    g.FillRectangle(foot,frame);
                }
            }
        }
        canvas.DrawImageUnscaled(banner,0,0);
    }
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);
        var g=e.Graphics;
        bool high=SystemInformation.HighContrast;
        if(!high)Masthead(g);
        var state=g.Save();g.ScaleTransform(UiScale,UiScale);
        if(!high){
            using(var b=new SolidBrush(Amber))g.FillRectangle(b,32,145,4,17);
            using(var b=new SolidBrush(Surface))g.FillRectangle(b,32,276,728,182);
            using(var b=new SolidBrush(Well))g.FillRectangle(b,0,471,792,80);
            using(var p=new Pen(Rule)){
                g.DrawLine(p,0,128,792,128);g.DrawLine(p,0,470,792,470);
                g.DrawLine(p,52,376,738,376);
                g.DrawRectangle(p,32,276,727,181);
            }
            if(summary!=null){
                using(var b=new SolidBrush(summary.ForeColor))g.FillRectangle(b,32,276,3,182);
            }
        }
        g.SmoothingMode=SmoothingMode.AntiAlias;
        Wordmark(g,high?ForeColor:Paper,high?ForeColor:Amber);
        if(summary!=null){
            g.TranslateTransform(61,302);
            using(var p=new Pen(summary.ForeColor,2f)){
                if(busy)g.DrawArc(p,-10,-10,20,20,-95,270);
                else{
                    g.DrawEllipse(p,-10,-10,20,20);
                    if(Verified()){
                        g.DrawLine(p,-5,0,-1,4);g.DrawLine(p,-1,4,5,-4);
                    }else{
                        if(Failure())g.RotateTransform(180);
                        g.DrawLine(p,0,-1,0,6);
                        g.DrawLine(p,0,-5,0,-3);
                    }
                }
            }
        }
        g.Restore(state);
    }
    void Lock(bool value){
        busy=value;progress.Visible=value;progress.Style=value?ProgressBarStyle.Marquee:ProgressBarStyle.Blocks;
        choice.Enabled=browse.Enabled=!value;
        turn.Enabled=!value&&Environment.OSVersion.Version>=new Version(6,1,7601);
        install.Enabled=undo.Enabled=false;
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
            // Full traversal is opt-in so manual selection is available promptly.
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
        if(busy)return;
        string path;
        try{path=GamePicker.Select(this,choice.SelectedItem as string);}
        catch(Exception ex){
            headline=new Msg("Invalid");current=Msg.Reason(ex);notes=new Msg("Hint");
            target=null;install.Enabled=undo.Enabled=false;action="Install";Render();return;
        }
        if(path==null)return;
        var known=choice.Items.Cast<string>().FirstOrDefault(v=>Disco.Igual(v,path));
        if(known==null)choice.Items.Add(path);
        if(Disco.Igual(choice.SelectedItem as string,path))Check();
        else choice.SelectedItem=known??path;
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
        try{target=new Plan(path,Say);}
        catch(Exception ex){
            target=null;install.Enabled=undo.Enabled=false;action="Install";
            headline=new Msg("Invalid");current=Msg.Reason(ex);notes=new Msg("Hint");
            Render();return;
        }
        dx=false;
        current=new Msg("CheckingFiles");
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
        try{Disco.RestrictDllSearch();}
        catch(Exception e){
            MessageBox.Show(Msg.Reason(e).ToString(),"Nexo BO1",MessageBoxButtons.OK,MessageBoxIcon.Error);
            Environment.ExitCode=1;
            return;
        }
        // DPI awareness is declared in the manifest. XP uses the system DPI.
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new Ventana());
    }

}
}
