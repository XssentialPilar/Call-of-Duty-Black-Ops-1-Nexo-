using System;
using System.Drawing;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace Nexo {
// This optional editor is local only. It cannot open a provider account,
// test a remote login or read a saved password back into the installer.
internal sealed class TurnSettings : PanelForm {
    const string Target="NEXO-BO1-TURN";
    readonly TextBox server,user,password,status;
    readonly Button store;
    internal TurnSettings():base(666,444){
        Text="NEXO   /   TURN";
        Caption("TURN   /   UDP",26,14,610,35,22,Amber,true);
        var help=Readout(28,58,610,48);
        Display(help,T("TurnHelp"));
        server=Field("TurnServer",110,false);
        user=Field("TurnUser",182,false);
        password=Field("TurnSecret",254,true);
        Caption("turn.example.org:3478",362,110,275,25,14,Muted).TextAlign=ContentAlignment.MiddleRight;
        status=Readout(28,328,610,47);
        status.AccessibleName=T("Progress");
        Display(status,T("TurnLocal"));
        ButtonAt("TurnForget",28,384,193,(s,e)=>Forget());
        CancelButton=ButtonAt("Close",236,384,193,(s,e)=>DialogResult=DialogResult.Cancel);
        store=ButtonAt("TurnSave",444,384,194,(s,e)=>SaveAccount(),true);
        ActiveControl=server;
        FormClosing+=(s,e)=>Wipe();
    }
    TextBox Field(string label,int top,bool secret){
        Caption(T(label),26,top,330,25,15,Color.White,true);
        var t=new TextBox{
            AccessibleName=T(label),UseSystemPasswordChar=secret,
            Font=Face(17),BackColor=Color.FromArgb(42,49,58),ForeColor=Color.White,
            BorderStyle=BorderStyle.FixedSingle,MaxLength=1024
        };
        t.SetBounds(28,top+28,610,30);
        t.TextChanged+=(s,e)=>{if(status!=null)Display(status,T("TurnLocal"));};
        Controls.Add(t);
        return t;
    }
    void Wipe(){
        password.Clear();password.ClearUndo();
    }
    static string Identity(string raw,string name){
        if(raw==null || raw.Length>320 || String.IsNullOrEmpty(name) || name.Length>512 ||
           !Regex.IsMatch(name,@"\A[\x21-\x7e]+\z"))return null;
        var match=Regex.Match(raw.Trim(),@"\A(?:turn:)?([a-zA-Z0-9.\-]{1,253})(?::([0-9]{1,5}))?(?:\?transport=udp)?\z",
                              RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
        if(!match.Success)return null;
        string host=match.Groups[1].Value;
        foreach(string label in host.Split('.'))
            if(label.Length==0 || label.Length>63 || label[0]=='-' || label[label.Length-1]=='-')return null;
        ushort port=3478;
        if(match.Groups[2].Success && (!UInt16.TryParse(match.Groups[2].Value,NumberStyles.None,
            CultureInfo.InvariantCulture,out port) || port==0))return null;
        return host.ToLowerInvariant()+":"+port.ToString(CultureInfo.InvariantCulture)+"/"+name;
    }
    [DllImport("user32.dll",ExactSpelling=true)]
    static extern int GetWindowTextW(IntPtr window,IntPtr chars,int capacity);
#if !TEST_NEXO
    [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)]
    struct Credential {
        internal uint Flags,Type;
        internal string TargetName,Comment;
        internal System.Runtime.InteropServices.ComTypes.FILETIME LastWritten;
        internal uint CredentialBlobSize;
        internal IntPtr CredentialBlob;
        internal uint Persist,AttributeCount;
        internal IntPtr Attributes,TargetAlias;
        internal string UserName;
    }
    [DllImport("advapi32.dll",CharSet=CharSet.Unicode,ExactSpelling=true,SetLastError=true)]
    static extern bool CredWriteW(ref Credential value,uint flags);
    [DllImport("advapi32.dll",CharSet=CharSet.Unicode,ExactSpelling=true,SetLastError=true)]
    static extern bool CredDeleteW(string target,uint type,uint flags);
#endif
    bool SaveLocal(string id,IntPtr blob,int length){
#if TEST_NEXO
        // Never use the real Windows vault in the installer fixture.
        return id=="turn.example.org:3478/123:demo" && length==4 && Marshal.ReadInt16(blob,2)==(short)'e';
#else
        var entry=new Credential{
            Type=1,TargetName=Target,UserName=id,CredentialBlob=blob,
            CredentialBlobSize=(uint)(2*length),Persist=2 // CRED_PERSIST_LOCAL_MACHINE, current user
        };
        return CredWriteW(ref entry,0);
#endif
    }
    void SaveAccount(){
        string id=Identity(server.Text,user.Text);
        const int capacity=514;
        IntPtr blob=Marshal.AllocHGlobal(2*capacity);
        string result="TurnInvalid";
        try{
            // No managed password string, command-line argument or temporary file.
            int n=GetWindowTextW(password.Handle,blob,capacity);
            bool valid=id!=null && n>0 && n<=512;
            for(int i=0;valid && i<n;++i){
                int c=Marshal.ReadInt16(blob,2*i);
                if(c<33 || c>126)valid=false;
            }
            if(valid)result=SaveLocal(id,blob,n)?"TurnSaved":"TurnError";
        }finally{
            for(int i=0;i<capacity;++i)Marshal.WriteInt16(blob,2*i,0);
            Marshal.FreeHGlobal(blob);Wipe();
        }
        Display(status,T(result));
    }
    void Forget(){
        if(MessageBox.Show(this,T("TurnAsk"),Text,MessageBoxButtons.YesNo,MessageBoxIcon.Question,
                           MessageBoxDefaultButton.Button2)!=DialogResult.Yes)return;
#if !TEST_NEXO
        if(!CredDeleteW(Target,1,0) && Marshal.GetLastWin32Error()!=1168){
            Display(status,T("TurnError"));return;
        }
#endif
        server.Clear();user.Clear();Wipe();Display(status,T("TurnCleared"));
    }
#if TEST_NEXO
    internal void CheckFields(){
        foreach(var input in new[]{"turns:host:443","http://host","host?transport=tcp","host:0","host:65536",
             "host:123/path","-host:123","host..name","host:3478#","127.0.0.1:3478\nhost"})
            if(Identity(input,"test")!=null)throw new Exception("TURN invalid URI");
        if(Identity("relay.example.org","test")!="relay.example.org:3478/test" ||
           Identity("host","bad\nname")!=null)throw new Exception("TURN validation");
        server.Text="turn:TURN.example.org:3478?transport=udp";user.Text="123:demo";password.Text="test";
        store.PerformClick();
        if(status.Text!=T("TurnSaved") || password.TextLength!=0)throw new Exception("TURN save");
        password.Text="a b";store.PerformClick();
        if(status.Text!=T("TurnInvalid") || password.TextLength!=0)throw new Exception("TURN password");
        server.Clear();user.Clear();
    }
#endif
}
}
