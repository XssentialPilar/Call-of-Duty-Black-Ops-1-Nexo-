using System;
using System.Text;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Diagnostics;
using System.Text.RegularExpressions;
using Microsoft.Win32;
using System.Runtime.InteropServices;
namespace Nexo {
internal static class Disco {
    static readonly string[] datos={@"main\iw_00.iwd",@"zone\common\common.ff",@"zone\common\common_mp.ff",@"zone\common\ui_mp.ff",@"zone\common\common_zombie.ff",@"zone\common\code_post_gfx.ff",@"zone\common\code_post_gfx_mp.ff","localization.txt","binkw32.dll"};
    internal static bool Igual(string a,string b){return string.Equals(a,b,StringComparison.OrdinalIgnoreCase);}
    public static bool Juego(string dir) {
        return Directory.Exists(dir) && datos.All(n=>File.Exists(Path.Combine(dir,n)));
    }
    // Preserve both Steam entry points, including offline and moved libraries.
    // No client credentials, app ID files or changes to Steam are needed.
    internal static bool SteamLibrary(string root){
        var dir=new DirectoryInfo(root);
        return dir.Parent!=null && Igual(dir.Parent.Name,"common") &&
               dir.Parent.Parent!=null && Igual(dir.Parent.Parent.Name,"steamapps");
    }
    internal static bool OurHost(string path){
        if(!File.Exists(path))return false;
        var v=FileVersionInfo.GetVersionInfo(path);
        return Igual(v.ProductName,"Nexo BO1") && Igual(v.InternalName,"Nexo BO1");
    }
    internal static bool Candidato(string exe,bool manual) {
        string n=Path.GetFileName(exe);
        if(Igual(n,"NexoBO1.exe") && SteamLibrary(Path.GetDirectoryName(Path.GetFullPath(exe))))return false;
        if(!File.Exists(exe)||!Igual(Path.GetExtension(n),".exe")||Regex.IsMatch(n,@"^(unins|setup|install|redist|dxsetup|vcredist|Nexo-)|^blackops(mp|server)\.",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant))return false;
        if(Igual(n,"BlackOps.exe")||Igual(n,"Call of Duty： Black Ops.exe"))return true;
        try{
            var v=FileVersionInfo.GetVersionInfo(exe);
            return Igual(v.OriginalFilename,"BlackOps.exe")||Igual(v.ProductName,"Nexo BO1")||
              Regex.IsMatch((v.FileDescription??"")+" "+v.ProductName,@"Black\s*Ops\b",RegexOptions.IgnoreCase)||
              (manual && String.IsNullOrEmpty(v.ProductName) && String.IsNullOrEmpty(v.FileDescription));
        }catch{return false;}
    }
    internal static IEnumerable<string> SteamDirs(string path){
        if(string.IsNullOrWhiteSpace(path))yield break;
        yield return path;
        string file=Path.Combine(path,@"steamapps\libraryfolders.vdf");
        if(!File.Exists(file))yield break;
        foreach(Match m in Regex.Matches(File.ReadAllText(file),@"(?im)^\s*""(?:path|\d+)""\s*""([A-Z]:\\[^""]*)"""))
            yield return m.Groups[1].Value.Replace(@"\\",@"\");
    }
    internal static List<string> Buscar(bool completo,Action<Msg> progreso,Func<bool> parar){
        var lista=new List<string>();
        var vistos=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        Action<string> comprobar=dir=>{
            try {
                if(string.IsNullOrWhiteSpace(dir)||!Path.IsPathRooted(dir)||dir.StartsWith(@"\\")||!vistos.Add(Path.GetFullPath(dir))||!Juego(dir))return;
                var f=Directory.GetFiles(dir,"*.exe").Where(x=>Candidato(x,false)).OrderByDescending(x=>Igual(Path.GetFileName(x),"BlackOps.exe")).ToArray();
                if(f.Length>0)lista.AddRange(f);
            }catch{}
        };
        var steam=new List<string>();
        var bases=new List<string>();
        foreach(var source in new[]{Registry.CurrentUser,Registry.LocalMachine}){
            foreach(string node in new[]{@"SOFTWARE\",@"SOFTWARE\WOW6432Node\"}){
                try{
                    using(var key=source.OpenSubKey(node+@"Valve\Steam"))
                       if(key!=null)foreach(string name in new[]{"SteamPath","InstallPath"})steam.Add(key.GetValue(name) as string);
                    using(var key=source.OpenSubKey(node+@"Activision\Call of Duty Black Ops"))
                        if(key!=null)comprobar(key.GetValue("InstallPath") as string);
                    using(var un=source.OpenSubKey(node+@"Microsoft\Windows\CurrentVersion\Uninstall")){
                        if(un==null)continue;
                        foreach(string app in un.GetSubKeyNames()){
                            using(var k=un.OpenSubKey(app)){
                                if(k==null||!Regex.IsMatch(Convert.ToString(k.GetValue("DisplayName")),@"Black\s*Ops\b",RegexOptions.IgnoreCase))continue;
                                comprobar(k.GetValue("InstallLocation") as string);
                                var icon=Convert.ToString(k.GetValue("DisplayIcon")).Trim().Split(',')[0].Trim('"');
                                if(icon.Length>0)comprobar(Path.GetDirectoryName(icon));
                            }
                        }
                    }
                }catch{}
            }
        }
        foreach(string pf in new[]{"ProgramFiles","ProgramW6432","ProgramFiles(x86)"}){
            string dir=Environment.GetEnvironmentVariable(pf);
            if(!String.IsNullOrEmpty(dir)){bases.Add(dir);steam.Add(Path.Combine(dir,"Steam"));}
        }
        foreach(DriveInfo drive in DriveInfo.GetDrives())try{
            if(drive.IsReady && (drive.DriveType==DriveType.Fixed || drive.DriveType==DriveType.Removable)){
                string d=drive.Name;
                foreach(var p in new[]{"","Games","Juegos","Program Files","Program Files (x86)","Activision","GOG Games"})bases.Add(Path.Combine(d,p));
                steam.Add(d+"SteamLibrary");steam.Add(d+"Steam");
            }
        }catch{}
        foreach(var s in steam.Distinct())try{
            foreach(string lib in SteamDirs(s)){
                string apps=Path.Combine(lib,"steamapps"),common=Path.Combine(apps,"common");
                bases.Add(common);
                foreach(string num in new[]{"42700","42710"}){
                    string acf=Path.Combine(apps,"appmanifest_"+num+".acf");
                    if(!File.Exists(acf))continue;
                    var m=Regex.Match(File.ReadAllText(acf),@"""installdir""\s*""([^""\\/:]+)""",RegexOptions.IgnoreCase);
                    if(m.Success)comprobar(Path.Combine(common,m.Groups[1].Value));
                }
            }
        }catch{}
        comprobar(AppDomain.CurrentDomain.BaseDirectory);
        foreach(string dir in bases.Distinct())try{
            if(!Directory.Exists(dir))continue;
            comprobar(dir);
            foreach(string sub in Directory.GetDirectories(dir)){
                if(parar())return lista;
                if(Regex.IsMatch(Path.GetFileName(sub),@"black.?ops|call.of.duty|cod.?bo|^bo1",RegexOptions.IgnoreCase))comprobar(sub);
            }
        }catch{}
        if(completo)foreach(var drive in DriveInfo.GetDrives()){
            if(drive.DriveType!=DriveType.Fixed && drive.DriveType!=DriveType.Removable)continue;
            var pendientes=new Stack<string>();pendientes.Push(drive.Name);
            int n=0;
            while(pendientes.Count>0 && !parar()){
                var dir=pendientes.Pop();
                try{
                    if((++n%1200)==1)progreso(new Msg("Scanning",drive.Name,n.ToString("N0")));
                    if(dir.Length>230|| (File.GetAttributes(dir)&FileAttributes.ReparsePoint)!=0)continue;
                    var name=Path.GetFileName(dir);
                    if(Igual(name,"Windows")||Igual(name,"System Volume Information")||Igual(name,"$Recycle.Bin")||Igual(name,"NexoBO1")||Igual(name,"AppData"))continue;
                    if(Igual(name,"zone")){comprobar(Path.GetDirectoryName(dir));continue;}
                    foreach(string c in Directory.GetDirectories(dir))pendientes.Push(c);
                }catch{}
            }
        }
        return lista.Distinct(StringComparer.OrdinalIgnoreCase).ToList();
    }
    // Inspect the PE headers as data. Never load candidate game code in the installer.
    internal static void PE(string path,bool bink) {
        using(var f=File.OpenRead(path))
        using(var r=new BinaryReader(f)){
            Action<bool> check=ok=>{if(!ok)throw Msg.Invalid("Not32",Path.GetFileName(path));};
            check(f.Length>=512 && r.ReadUInt16()==0x5A4D);
            f.Position=60; long off=r.ReadUInt32();check(off+248<=f.Length); f.Position=off;
            check(r.ReadUInt32()==0x4550 && r.ReadUInt16()==0x14c);
            int sections=r.ReadUInt16();check(sections>0&&sections<=96);f.Position=off+20;
            int size=r.ReadUInt16(),flags=r.ReadUInt16();
            check((flags&2)!=0&&((flags&8192)!=0)==bink && r.ReadUInt16()==267);
            if(!bink)return;
            Func<uint,long> pos=rva=>{
                for(int i=0;i<sections;i++){
                    f.Position=off+24+size+40*i+12;
                    long start=r.ReadUInt32(),len=r.ReadUInt32(),raw=r.ReadUInt32();
                    if(rva>=start&&rva-start<len&&raw+rva-start<f.Length)return raw+rva-start;
                }
                throw Msg.Invalid("Video");
            };
            f.Position=off+120;long exp=pos(r.ReadUInt32());f.Position=exp+24;
            int count=r.ReadInt32(); check(count>0&&count<4096);
            f.Position=exp+32;long names=pos(r.ReadUInt32());
            var exports=new HashSet<string>();
            for(int i=0;i<count;i++){
                f.Position=names+4*i;f.Position=pos(r.ReadUInt32());var n=new StringBuilder();
                for(int j=0;j<160;j++){byte c=r.ReadByte();if(c==0)break;n.Append((char)c);}
                exports.Add(n.ToString());
            }
            foreach(string symbol in Contents.Bink)check(exports.Contains(symbol));
        }
    }
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern IntPtr GetModuleHandle(string name);
    [DllImport("kernel32.dll",CharSet=CharSet.Ansi,ExactSpelling=true)] static extern IntPtr GetProcAddress(IntPtr dll,string name);
    public static bool Revisar(string exe){
        string dir=Path.GetDirectoryName(exe);
        if(Environment.OSVersion.Platform!=PlatformID.Win32NT||Environment.OSVersion.Version<new Version(6,1,7601)||
           GetProcAddress(GetModuleHandle("kernel32.dll"),"AddDllDirectory")==IntPtr.Zero)
            throw Msg.Unsupported("OS");
        if(!Juego(dir)||!Candidato(exe,true))throw Msg.Invalid("Layout");
        if(dir.Length>175||exe.Length>220||exe.StartsWith(@"\\")||Encoding.Default.GetString(Encoding.Default.GetBytes(dir))!=dir)
            throw Msg.IO("ShortPath");
        foreach(string n in datos)if(new FileInfo(Path.Combine(dir,n)).Length==0)throw Msg.Invalid("Empty",n);
        PE(exe,false);PE(Path.Combine(dir,"binkw32.dll"),true);
        string system=Environment.SystemDirectory;
        foreach(var n in new[]{"d3d9.dll","dwmapi.dll","dxgi.dll","xinput9_1_0.dll"})
            if(!File.Exists(Path.Combine(system,n)))throw Msg.IO("Component",n);
        return !File.Exists(Path.Combine(system,"d3dx9_43.dll"));
    }
}
}
