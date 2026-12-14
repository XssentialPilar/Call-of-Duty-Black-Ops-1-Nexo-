using System;
using System.IO;
using System.Linq;
using System.Windows.Forms;
using System.Drawing;

namespace Nexo {
internal class PanelForm : Form {
    protected static readonly Color Amber=Color.FromArgb(255,176,57), Muted=Color.FromArgb(182,191,200);
    protected static string T(string key){return Languages.T(key);}
    protected static Font Face(int size,bool bold=false){
        return new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
    }
    protected PanelForm(int width,int height){
        Text=T("Title");
        AutoScaleMode=AutoScaleMode.None;
        Font=Face(15);
        FormBorderStyle=FormBorderStyle.FixedSingle;
        MaximizeBox=false;
        BackColor=Color.FromArgb(19,23,29);
        ForeColor=Color.White;
        ClientSize=new Size(width,height);
        DoubleBuffered=true;
        StartPosition=FormStartPosition.CenterParent;
        MinimizeBox=ShowInTaskbar=ShowIcon=false;
    }
    protected Label Caption(string text,int x,int y,int w,int h,int size,Color c,bool bold=false){
        var l=new Label{Text=text,ForeColor=c,BackColor=Color.Transparent,Font=Face(size,bold),
            AutoEllipsis=true,UseMnemonic=false};
        l.SetBounds(x,y,w,h);Controls.Add(l);return l;
    }
    sealed class ActionButton : Button {
        protected override void OnPaint(PaintEventArgs e){
            if(Enabled||SystemInformation.HighContrast){base.OnPaint(e);return;}
            e.Graphics.Clear(Color.FromArgb(35,41,49));
            TextRenderer.DrawText(e.Graphics,Text,Font,ClientRectangle,Color.FromArgb(154,165,178),
                TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.NoPrefix);
        }
    }
    protected Button ButtonAt(string key,int x,int y,int w,EventHandler click,bool primary=false){
        var b=new ActionButton{Text=T(key),BackColor=primary?Amber:Color.FromArgb(42,49,58),
            ForeColor=primary?BackColor:Color.White,UseMnemonic=false,FlatStyle=FlatStyle.Flat,
            Cursor=Cursors.Hand,Font=Face(15,true)};
        b.FlatAppearance.BorderSize=0;b.SetBounds(x,y,w,40);b.Click+=click;Controls.Add(b);return b;
    }
    protected TextBox Readout(int x,int y,int w,int h){
        var t=new TextBox{Multiline=true,ReadOnly=true,BorderStyle=BorderStyle.None,
            BackColor=BackColor,ForeColor=Color.White,ShortcutsEnabled=false};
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
    internal Confirmation(string path,bool restore,bool dx,bool steam=false):base(706,384){
        Caption(T(restore?"AskRestore":"AskInstall"),24,18,658,55,20,Amber,true);
        var file=Readout(28,78,650,65);file.AccessibleName=T("Exe");Display(file,path);
        var notes=Readout(28,150,650,146);
        string text=T(restore?"Keep":steam?"SteamKeep":"Replace");
        if(!restore&&dx)text+="\r\n\r\n"+T("DirectX");
        if(!steam&&!Disco.Candidato(path,false))text+="\r\n\r\n"+T("Unknown");
        Display(notes,text);
        var cancel=ButtonAt("Cancel",326,316,170,(s,e)=>DialogResult=DialogResult.Cancel);
        ButtonAt("Confirm",508,316,170,(s,e)=>DialogResult=DialogResult.OK,true);
        CancelButton=cancel;
        ActiveControl=cancel;
    }
}

// Use a local picker so every action follows the selected language, even
// when it differs from the language of the Windows shell.
internal sealed class GamePicker : PanelForm {
    readonly TextBox location=new TextBox();
    readonly ListBox listing=new ListBox();
    readonly Label hint;
    string folder;
    internal string FileName {get;private set;}

    internal GamePicker(string current):base(732,514){
        Text=T("Select");
        Caption(T("Location"),24,16,676,32,18,Amber,true);
        location.SetBounds(28,56,482,30);location.AccessibleName=T("Location");Controls.Add(location);
        location.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Enter){e.SuppressKeyPress=true;Visit(location.Text);}};
        var up=ButtonAt("Up",518,48,186,(s,e)=>{
            var parent=string.IsNullOrEmpty(folder)?null:Directory.GetParent(folder);
            Visit(parent==null?"":parent.FullName);
        });
        listing.SetBounds(28,104,676,264);
        listing.HorizontalScrollbar=true;listing.IntegralHeight=false;
        listing.BorderStyle=BorderStyle.None;listing.BackColor=Color.FromArgb(34,41,50);
        listing.ForeColor=Color.White;listing.AccessibleName=T("Exe");
        listing.SelectedIndexChanged+=(s,e)=>{
            if(listing.SelectedItem!=null)location.Text=Path.Combine(folder,listing.SelectedItem.ToString());
        };
        listing.DoubleClick+=(s,e)=>Visit(location.Text);
        listing.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Back){e.SuppressKeyPress=true;up.PerformClick();}};
        Controls.Add(listing);
        hint=Caption(T("PickHint"),25,381,680,54,15,Muted);
        CancelButton=ButtonAt("Cancel",352,448,170,(s,e)=>DialogResult=DialogResult.Cancel);
        AcceptButton=ButtonAt("Open",534,448,170,(s,e)=>Visit(location.Text),true);
        Visit(String.IsNullOrEmpty(current)?"":Path.GetDirectoryName(current));
    }
    internal void Visit(string value){
        try{
            string path=value.Trim().Trim('"');
            if(path.Length>0){
                if(!Path.IsPathRooted(path))path=Path.Combine(folder??"",path);
                if(path.Length<3||path[1]!=':'||!(path[2]=='\\'||path[2]=='/'))throw Msg.IO("ShortPath");
                path=Path.GetFullPath(path);
                if(!Directory.Exists(path)){
                    if(!File.Exists(path)||!Disco.Igual(Path.GetExtension(path),".exe"))throw Msg.IO("PickHint");
                    FileName=path;DialogResult=DialogResult.OK;return;
                }
            }
            var items=path.Length==0?DriveInfo.GetDrives().Where(d=>d.DriveType!=DriveType.Network)
                .Select(d=>d.Name).ToArray():Directory.GetDirectories(path).Select(d=>Path.GetFileName(d)+@"\")
                .OrderBy(d=>d).Concat(Directory.GetFiles(path,"*.exe").Select(f=>Path.GetFileName(f))
                .OrderBy(f=>f)).ToArray();
            folder=path;location.Text=path;
            listing.BeginUpdate();
            try{listing.Items.Clear();listing.Items.AddRange(items);}
            finally{listing.EndUpdate();}
            hint.Text=T("PickHint");
        }catch(Exception e){hint.Text=Msg.Reason(e).ToString();}
    }
}
}
