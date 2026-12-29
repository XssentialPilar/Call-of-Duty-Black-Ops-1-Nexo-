using System;
using System.IO;
using System.Linq;
using System.Windows.Forms;
using System.Drawing;
using System.Drawing.Drawing2D;

namespace Nexo {
internal class PanelForm : Form {
    protected static readonly Color Amber=Color.FromArgb(255,166,44), Muted=Color.FromArgb(188,200,206),
        Paper=Color.FromArgb(247,247,241), Coal=Color.FromArgb(19,26,31),
        Well=Color.FromArgb(10,15,19), Surface=Color.FromArgb(31,41,48),
        Rule=Color.FromArgb(74,88,97);
    protected float UiScale=1f;
    protected static string T(string key){return Languages.T(key);}
    protected static Font Face(int size,bool bold=false){
        string family=Environment.OSVersion.Version.Major<6?"Tahoma":"Segoe UI";
        return new Font(family,size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
    }
    protected PanelForm(int width,int height){
        Text=T("Title");
        AutoScaleMode=AutoScaleMode.None;
        Font=Face(15);
        FormBorderStyle=FormBorderStyle.FixedSingle;
        MaximizeBox=false;
        BackColor=SystemInformation.HighContrast?SystemColors.Window:Coal;
        ForeColor=SystemInformation.HighContrast?SystemColors.WindowText:Paper;
        ClientSize=new Size(width,height);
        DoubleBuffered=true;
        StartPosition=FormStartPosition.CenterParent;
        MinimizeBox=ShowInTaskbar=ShowIcon=false;
    }
    // All dialog coordinates and pixel fonts use the same 96-DPI grid.
    // Apply the scale only once, after the derived dialog has added its
    // controls, and leave room for the native title bar and taskbar.
    protected override void OnLoad(EventArgs e){
        Rectangle work=Screen.FromControl(this).WorkingArea;
        using(var g=CreateGraphics()){
            UiScale=Math.Min(g.DpiX/96f,Math.Min(
                (work.Width-Width+ClientSize.Width-8)/(float)ClientSize.Width,
                (work.Height-Height+ClientSize.Height-8)/(float)ClientSize.Height));
        }
        UiScale=Math.Max(.65f,UiScale);
        if(Math.Abs(UiScale-1f)>.005f){
            SuspendLayout();
            ClientSize=new Size(Px(ClientSize.Width),Px(ClientSize.Height));
            foreach(Control c in Controls){
                Rectangle r=c.Bounds;
                var f=c.Font;
                c.Font=new Font(f.FontFamily,f.Size*UiScale,f.Style,GraphicsUnit.Pixel);
                c.SetBounds(Px(r.Left),Px(r.Top),Px(r.Right)-Px(r.Left),Px(r.Bottom)-Px(r.Top));
                var combo=c as ComboBox;
                if(combo!=null){
                    combo.DropDownWidth=Math.Min(work.Width,Math.Max(combo.Width,Px(combo.DropDownWidth)));
                    if(!combo.IntegralHeight)combo.DropDownHeight=Px(combo.DropDownHeight);
                    if(combo.DrawMode!=DrawMode.Normal)combo.ItemHeight=Px(26);
                }
            }
            ResumeLayout();
            if(StartPosition==FormStartPosition.CenterParent && Owner!=null)CenterToParent();
            else CenterToScreen();
        }
        base.OnLoad(e);
    }
    protected int Px(int value){return (int)Math.Round(value*UiScale);}
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);
        if(SystemInformation.HighContrast)return;
        using(var accent=new SolidBrush(Amber))
            e.Graphics.FillRectangle(accent,0,0,Width,Math.Max(2,Px(2)));
    }
    protected Label Caption(string text,int x,int y,int w,int h,int size,Color c,bool bold=false){
        var l=new Label{Text=text,ForeColor=SystemInformation.HighContrast?SystemColors.WindowText:c,
            BackColor=Color.Transparent,Font=Face(size,bold),AutoEllipsis=true,UseMnemonic=false};
        l.SetBounds(x,y,w,h);Controls.Add(l);return l;
    }
    sealed class ActionButton : Button {
        internal bool Primary;
        internal string Role;
        bool hot,down;
        protected override void OnMouseEnter(EventArgs e){base.OnMouseEnter(e);hot=true;Invalidate();}
        protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);hot=down=false;Invalidate();}
        protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);down=e.Button==MouseButtons.Left;Invalidate();}
        protected override void OnMouseUp(MouseEventArgs e){down=false;Invalidate();base.OnMouseUp(e);}
        protected override void OnEnabledChanged(EventArgs e){base.OnEnabledChanged(e);if(!Enabled)hot=down=false;}
        protected override void OnPaint(PaintEventArgs e){
            if(SystemInformation.HighContrast){base.OnPaint(e);return;}
            var g=e.Graphics;
            bool active=Enabled&&(hot||Focused);
            Color bg=!Enabled?Color.FromArgb(28,36,42):
                Primary?(down?Color.FromArgb(234,145,28):active?Color.FromArgb(255,195,96):Amber):
                down?Muted:active?Paper:Surface;
            Color fg=!Enabled?Color.FromArgb(158,170,178):Primary||active?Well:Paper;
            if(Role=="Close"&&!active)bg=Parent is Ventana?Well:Parent.BackColor;
            g.Clear(bg);
            if(!active&&!Primary&&Role!="Close")using(var p=new Pen(Enabled?Rule:Color.FromArgb(49,62,70)))
                g.DrawRectangle(p,0,0,Width-1,Height-1);
            if(Enabled&&(active||Primary))using(var b=new SolidBrush(Primary?Color.FromArgb(255,209,136):Amber)){
                int thickness=Math.Max(2,Height/14);
                if(Primary)g.FillRectangle(b,0,0,Width,thickness);
                else g.FillRectangle(b,0,0,thickness,Height);
            }
            var flags=TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|
                TextFormatFlags.NoPrefix|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis;
            var area=ClientRectangle;
            bool folder=Role=="Browse",scan=Role=="Scan"&&Text!=T("Stop"),back=Role=="Restore";
            int gap=Height*2/3;
            var textSize=TextRenderer.MeasureText(g,Text,Font);
            if((folder||scan||Primary||back)&&Width>=textSize.Width+gap+16){
                int x=(Width-textSize.Width-gap)/2;
                var state=g.Save();
                g.TranslateTransform(x,Height*.5f);
                g.ScaleTransform(Height/40f,Height/40f);
                g.SmoothingMode=SmoothingMode.AntiAlias;
                using(var p=new Pen(fg,1.65f)){
                    if(folder)g.DrawPolygon(p,new Point[]{new Point(1,-6),new Point(7,-6),new Point(9,-4),
                        new Point(17,-4),new Point(17,6),new Point(1,6)});
                    else if(back){
                        g.DrawArc(p,2,-7,14,14,202,286);
                        g.DrawLine(p,2,-8,2,-2);g.DrawLine(p,2,-2,8,-2);
                    }
                    else if(scan){g.DrawEllipse(p,2,-7,11,11);g.DrawLine(p,11,2,16,7);}
                    else if(Role=="Install"&&!Enabled&&Text==T("Verified")){
                        g.DrawLine(p,1,0,7,5);g.DrawLine(p,7,5,16,-6);
                    }
                    else{
                        g.DrawLine(p,2,0,16,0);g.DrawLine(p,10,-6,16,0);g.DrawLine(p,10,6,16,0);
                    }
                }
                g.Restore(state);
                area.X+=gap;area.Width-=gap;
            }
            TextRenderer.DrawText(g,Text,Font,area,fg,flags);
            if(Focused&&ShowFocusCues)
                ControlPaint.DrawFocusRectangle(g,Rectangle.Inflate(ClientRectangle,-4,-4),fg,bg);
        }
    }
    protected Button ButtonAt(string key,int x,int y,int w,EventHandler click,bool primary=false){
        var b=new ActionButton{Role=key,Primary=primary,Text=T(key),BackColor=primary?Amber:Surface,
            ForeColor=primary?BackColor:Color.White,UseMnemonic=false,FlatStyle=FlatStyle.Flat,
            Cursor=Cursors.Hand,Font=Face(15,true)};
        if(SystemInformation.HighContrast){b.FlatStyle=FlatStyle.System;b.UseVisualStyleBackColor=true;}
        b.FlatAppearance.BorderSize=0;b.SetBounds(x,y,w,40);b.Click+=click;Controls.Add(b);return b;
    }
    protected TextBox Readout(int x,int y,int w,int h){
        var t=new TextBox{Multiline=true,ReadOnly=true,BorderStyle=BorderStyle.None,
            BackColor=BackColor,ForeColor=ForeColor,ShortcutsEnabled=false};
        t.SetBounds(x,y,w,h);Controls.Add(t);return t;
    }
    protected static void Display(TextBox box,string text){
        if(box.Text==text)return;
        box.Text=text;
        box.ScrollBars=box.GetPreferredSize(new Size(box.Width,0)).Height>box.Height
            ?ScrollBars.Vertical:ScrollBars.None;
        box.SelectionStart=0;box.ScrollToCaret();
    }
}

internal sealed class Confirmation : PanelForm {
    internal Confirmation(string path,bool restore,bool dx,bool steam=false,int packs=-1):base(706,424){
        Caption(T(restore?"AskRestore":"AskInstall"),38,17,644,55,21,Paper,true)
            .TextAlign=ContentAlignment.MiddleLeft;
        var file=Readout(42,89,622,50);
        if(!SystemInformation.HighContrast){file.BackColor=Surface;file.ForeColor=Paper;}
        file.AccessibleName=T("Exe");Display(file,path);
        var notes=Readout(28,168,650,159);
        string text=T(restore?"Keep":steam?"SteamKeep":"Replace");
        if(!restore&&packs>=0)text+="\r\n\r\n"+new Msg("PacksConfirm",packs);
        if(!restore&&dx)text+="\r\n\r\n"+T("DirectX");
        if(!steam&&!Disco.Candidato(path,false))text+="\r\n\r\n"+T("Unknown");
        Display(notes,text);
        var cancel=ButtonAt("Cancel",326,356,170,(s,e)=>DialogResult=DialogResult.Cancel);
        ButtonAt("Confirm",508,356,170,(s,e)=>DialogResult=DialogResult.OK,true);
        CancelButton=cancel;
        ActiveControl=cancel;
    }
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);
        if(SystemInformation.HighContrast)return;
        var g=e.Graphics;
        var state=g.Save();g.ScaleTransform(UiScale,UiScale);
        using(var b=new SolidBrush(Surface))g.FillRectangle(b,28,76,650,74);
        using(var b=new SolidBrush(Amber))g.FillRectangle(b,28,36,4,18);
        using(var p=new Pen(Rule))g.DrawRectangle(p,28,76,649,73);
        using(var p=new Pen(Rule))g.DrawLine(p,28,337,678,337);
        g.Restore(state);
    }
}

// WinForms uses the shell's Common Item Dialog on modern Windows and
// GetOpenFileName on older systems. No custom file browser or shell hooks.
internal static class GamePicker {
    internal static OpenFileDialog Create(string current, bool modern) {
        var d=new OpenFileDialog{
            Title=Languages.T("Select"),
            Filter=Languages.T("Exe")+" (*.exe)|*.exe",
            FilterIndex=1,DefaultExt="exe",AddExtension=true,
            CheckFileExists=true,CheckPathExists=true,ValidateNames=true,
            RestoreDirectory=true,Multiselect=false,DereferenceLinks=true,
            AutoUpgradeEnabled=modern
        };
        if(!String.IsNullOrEmpty(current)&&File.Exists(current)){
            d.InitialDirectory=Path.GetDirectoryName(current);
            d.FileName=Path.GetFileName(current);
        }
        return d;
    }
    internal static string Select(IWin32Window owner,string current){
        if(Environment.OSVersion.Version.Major>=6){
            try{return Show(owner,current,true);}
            catch(System.Runtime.InteropServices.COMException){ /* classic shell fallback */ }
            catch(PlatformNotSupportedException){ /* classic shell fallback */ }
        }
        return Show(owner,current,false);
    }
    static string Show(IWin32Window owner,string current,bool modern){
        using(var d=Create(current,modern)){
            return d.ShowDialog(owner)==DialogResult.OK?Validate(d.FileName):null;
        }
    }
    internal static string Validate(string path){
        string full=Disco.LocalPath(path);
        if(!Disco.Igual(Path.GetExtension(full),".exe")||!File.Exists(full))
            throw Msg.Invalid("Layout");
        return full;
    }
}
}
