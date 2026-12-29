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
    // The file picker and automatic detection both reach Plan. Enforce the
    // same drive-qualified form there, including for restore-only operations.
    internal static string LocalPath(string value){
        if(String.IsNullOrEmpty(value) || !Regex.IsMatch(value,@"^[a-zA-Z]:[\\/]") ||
           value.IndexOf(':',2)>=0 || value.IndexOfAny(Path.GetInvalidPathChars())>=0)
            throw Msg.IO("ShortPath");
        return Path.GetFullPath(value);
    }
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
        if(!File.Exists(exe)||!Igual(Path.GetExtension(n),".exe")||Regex.IsMatch(n,@"^(unins|setup|install|redist|dxsetup|vcredist|Nexo-)|^black[\s_-]*ops[\s_-]*(mp|server)(?:[.\s_-]|$)",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant))return false;
        // Match Plan.Check: only the original SP entry point may be selected
        // in a Steam library, even if a second launcher has BO1 version info.
        if(!Igual(n,"BlackOps.exe") && SteamLibrary(Path.GetDirectoryName(Path.GetFullPath(exe))))return false;
        try{
            var v=FileVersionInfo.GetVersionInfo(exe);
            if(Igual(v.OriginalFilename,"BlackOpsMP.exe")||Igual(v.OriginalFilename,"BlackOpsServer.exe"))return false;
            if(Igual(n,"BlackOps.exe")||Igual(n,"Call of Duty： Black Ops.exe"))return true;
            return Igual(v.OriginalFilename,"BlackOps.exe")||Igual(v.ProductName,"Nexo BO1")||
              Regex.IsMatch((v.FileDescription??"")+" "+v.ProductName,@"Black\s*Ops\b",RegexOptions.IgnoreCase)||
              (manual && String.IsNullOrEmpty(v.ProductName) && String.IsNullOrEmpty(v.FileDescription));
        }catch{return false;}
    }
    // Normalize discovery hints before checking the filesystem. A bare drive
    // letter, UNC, or relative path must not resolve via the setup's working dir.
    static string Local(string raw){
        if(string.IsNullOrWhiteSpace(raw))return null;
        string path=raw.Trim().Trim('"').Replace('/','\\');
        if(!Regex.IsMatch(path,@"^[a-zA-Z]:\\"))return null;
        try{
            string full=Path.GetFullPath(path);
            return full.Length>3?full.TrimEnd('\\'):full;
        }catch{return null;}
    }
    static string ExeDir(string raw){
        if(string.IsNullOrWhiteSpace(raw))return null;
        // A comma is legal in a directory. Only remove the icon resource index.
        string path=Local(Regex.Replace(raw,@",\s*-?\d+\s*$",""));
        return path==null?null:Path.GetDirectoryName(path);
    }
    internal static IEnumerable<string> SteamDirs(string path){
        path=Local(path);
        if(path==null)yield break;
        var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase){path};
        yield return path;
        foreach(string folder in new[]{"steamapps","config"}){
            string file=Path.Combine(path,folder,"libraryfolders.vdf");
            if(!File.Exists(file))continue;
            string text;
            try{text=File.ReadAllText(file);}catch{continue;}
            foreach(Match m in Regex.Matches(text,@"(?im)^\s*""(?:path|\d+)""\s*""([A-Z]:[\\/][^""]*)""")){
                string lib=Local(m.Groups[1].Value.Replace(@"\\",@"\"));
                if(lib!=null && seen.Add(lib))yield return lib;
            }
        }
    }
    static IEnumerable<RegistryView> Views(){
        // The first pass always uses the installer's native (x86) view. Do
        // not rely on WOW64 being present just to list local installations.
        yield return RegistryView.Default;
        bool wow=false;
        try{wow=Environment.Is64BitOperatingSystem;}
        catch(EntryPointNotFoundException){}
        catch(DllNotFoundException){}
        catch(PlatformNotSupportedException){}
        if(wow)yield return RegistryView.Registry64;
    }
    static IEnumerable<DriveInfo> LocalDrives(){
        // Skip empty card readers and removable media ejected between passes.
        DriveInfo[] drives;
        try{drives=DriveInfo.GetDrives();}catch(IOException){drives=new DriveInfo[0];}
        foreach(var drive in drives){
            bool ready=false;
            try{
                ready=(drive.DriveType==DriveType.Fixed || drive.DriveType==DriveType.Removable) && drive.IsReady;
            }catch(IOException){}catch(UnauthorizedAccessException){}
            if(ready)yield return drive;
        }
    }
    internal static List<string> Buscar(bool completo,Action<Msg> progreso,Func<bool> parar){
        var lista=new List<string>();
        var vistos=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        Action<string> comprobar=dir=>{
            try {
                dir=Local(dir);
                if(dir==null||!vistos.Add(dir)||!Juego(dir))return;
                var f=Directory.GetFiles(dir,"*.exe").Where(x=>Candidato(x,false)).OrderByDescending(x=>Igual(Path.GetFileName(x),"BlackOps.exe")).ToArray();
                if(f.Length>0)lista.AddRange(f);
            }catch{}
        };
        var steam=new List<string>();
        var bases=new List<string>();
        // Setup runs as x86. Ask Windows for each view instead of traversing
        // WOW6432Node inside an already redirected hive.
        foreach(var hive in new[]{RegistryHive.CurrentUser,RegistryHive.LocalMachine}){
            foreach(var view in Views()){
                try{using(var source=RegistryKey.OpenBaseKey(hive,view)){
                    using(var key=source.OpenSubKey(@"SOFTWARE\Valve\Steam"))
                        if(key!=null){
                            foreach(string name in new[]{"SteamPath","InstallPath"})steam.Add(key.GetValue(name) as string);
                            steam.Add(ExeDir(key.GetValue("SteamExe") as string));
                        }
                    foreach(var title in new[]{"Call of Duty Black Ops","Call of Duty - Black Ops","Call of Duty: Black Ops"})
                        using(var key=source.OpenSubKey(@"SOFTWARE\Activision\"+title))
                            if(key!=null)comprobar(key.GetValue("InstallPath") as string);
                    using(var un=source.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall")){
                        if(un==null)continue;
                        foreach(string app in un.GetSubKeyNames()){
                            if(parar())return lista;
                            try{using(var k=un.OpenSubKey(app)){
                                if(k==null)continue;
                                if(!Igual(app,"Steam App 42700") && !Igual(app,"Steam App 42710") &&
                                   !Regex.IsMatch(Convert.ToString(k.GetValue("DisplayName")),@"Black\s*Ops\b",RegexOptions.IgnoreCase))continue;
                                comprobar(k.GetValue("InstallLocation") as string);
                                comprobar(ExeDir(k.GetValue("DisplayIcon") as string));
                            }}catch{}
                        }
                    }
                }}catch{}
            }
        }
        foreach(string pf in new[]{"ProgramFiles","ProgramW6432","ProgramFiles(x86)"}){
            string dir=Environment.GetEnvironmentVariable(pf);
            if(!String.IsNullOrEmpty(dir)){bases.Add(dir);steam.Add(Path.Combine(dir,"Steam"));}
        }
        foreach(DriveInfo drive in LocalDrives()){
            string d=drive.Name;
            foreach(var p in new[]{"","Games","Juegos","Program Files","Program Files (x86)","Activision","GOG Games"})bases.Add(Path.Combine(d,p));
            steam.Add(d+"SteamLibrary");steam.Add(d+"Steam");
        }
        foreach(var s in steam.Distinct(StringComparer.OrdinalIgnoreCase))try{
            foreach(string lib in SteamDirs(s)){
                if(parar())return lista;
                string apps=Path.Combine(lib,"steamapps"),common=Path.Combine(apps,"common");
                bases.Add(common);
                foreach(string num in new[]{"42700","42710"})try{
                    string acf=Path.Combine(apps,"appmanifest_"+num+".acf");
                    if(!File.Exists(acf))continue;
                    var m=Regex.Match(File.ReadAllText(acf),@"""installdir""\s*""([^""\\/:]+)""",RegexOptions.IgnoreCase);
                    if(!m.Success)continue;
                    var root=Local(Path.Combine(common,m.Groups[1].Value));
                    if(root!=null && Igual(Path.GetDirectoryName(root),common))comprobar(root);
                }catch{}
            }
        }catch{}
        comprobar(AppDomain.CurrentDomain.BaseDirectory);
        foreach(string dir in bases.Distinct(StringComparer.OrdinalIgnoreCase))try{
            if(parar())return lista;
            if(!Directory.Exists(dir))continue;
            comprobar(dir);
            foreach(string sub in Directory.GetDirectories(dir)){
                if(parar())return lista;
                if(Regex.IsMatch(Path.GetFileName(sub),@"black.?ops|call.of.duty|cod.?bo|^bo1",RegexOptions.IgnoreCase))comprobar(sub);
            }
        }catch{}
        if(completo)foreach(var drive in LocalDrives()){
            var pendientes=new Stack<string>();pendientes.Push(drive.Name);
            int n=0;
            while(pendientes.Count>0 && !parar()){
                var dir=pendientes.Pop();
                try{
                    if((++n%1200)==1)progreso(new Msg("Scanning",drive.Name,n.ToString("N0")));
                    if(dir.Length>230|| (File.GetAttributes(dir)&FileAttributes.ReparsePoint)!=0)continue;
                    var name=Path.GetFileName(dir);
                    if(Igual(name,"Windows")||Igual(name,"System Volume Information")||Igual(name,"$Recycle.Bin")||
                       Igual(name,"RECYCLER")||Igual(name,"Recycled")||Igual(name,"NexoBO1")||Igual(name,"AppData"))continue;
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
            check(size>=104 && off+24+size+40L*sections<=f.Length &&
                  (flags&2)!=0&&((flags&8192)!=0)==bink && r.ReadUInt16()==267);
            if(!bink)return;
            Func<uint,int,long> pos=(rva,bytes)=>{
                for(int i=0;i<sections;i++){
                    f.Position=off+24+size+40*i+12;
                    long start=r.ReadUInt32(),len=r.ReadUInt32(),raw=r.ReadUInt32();
                    long delta=rva-start;
                    if(delta>=0 && delta+bytes<=len && raw+delta+bytes<=f.Length)return raw+delta;
                }
                throw Msg.Invalid("Video");
            };
            f.Position=off+116;check(r.ReadUInt32()>0);
            long exp=pos(r.ReadUInt32(),40);f.Position=exp+24;
            int count=r.ReadInt32(); check(count>0&&count<4096);
            f.Position=exp+32;long names=pos(r.ReadUInt32(),4*count);
            var exports=new HashSet<string>();
            for(int i=0;i<count;i++){
                f.Position=names+4*i;uint name=r.ReadUInt32();f.Position=pos(name,1);
                var n=new StringBuilder();
                for(int j=0;j<160;j++){
                    check(f.Position<f.Length);
                    byte c=r.ReadByte();if(c==0)break;n.Append((char)c);
                }
                check(n.Length<160);pos(name,n.Length+1);
                exports.Add(n.ToString());
            }
            foreach(string symbol in Contents.Bink)check(exports.Contains(symbol));
        }
    }
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)] static extern IntPtr GetModuleHandleW(string name);
    [DllImport("kernel32.dll",CharSet=CharSet.Ansi,ExactSpelling=true)] static extern IntPtr GetProcAddress(IntPtr dll,string name);
    // Resolve optional entry points only on demand. Discovery and the file
    // picker have no dependency on newer Windows loader or process APIs.
    internal static IntPtr KernelAddress(string name){
        try{
            var kernel=GetModuleHandleW("kernel32.dll");
            return kernel==IntPtr.Zero?IntPtr.Zero:GetProcAddress(kernel,name);
        }catch(EntryPointNotFoundException){return IntPtr.Zero;}
         catch(DllNotFoundException){return IntPtr.Zero;}
         catch(BadImageFormatException){return IntPtr.Zero;}
    }
    [UnmanagedFunctionPointer(CallingConvention.Winapi,SetLastError=true)]
    delegate bool SystemSearch(uint flags);
    [UnmanagedFunctionPointer(CallingConvention.Winapi,CharSet=CharSet.Unicode,SetLastError=true)]
    delegate bool LegacySearch(string directory);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    delegate bool SetPolicy(int policy,ref uint flags,uint size);
    // Match the host's best-effort policies where supported. Older systems
    // can lack the export, the policy or just the PreferSystem32Images bit.
    static void RestrictImageLoads(){
        var address=KernelAddress("SetProcessMitigationPolicy");
        if(address==IntPtr.Zero)return;
        var apply=(SetPolicy)Marshal.GetDelegateForFunctionPointer(address,typeof(SetPolicy));
        const int extensionPoints=6,imageLoad=10;
        const uint noRemote=1,noLowIntegrity=2,preferSystem=4;
        uint disabled=1,images=noRemote|noLowIntegrity|preferSystem;
        apply(extensionPoints,ref disabled,sizeof(uint));
        if(!apply(imageLoad,ref images,sizeof(uint))){
            images=noRemote|noLowIntegrity;
            apply(imageLoad,ref images,sizeof(uint));
        }
    }
    // Only the setup process is affected. Its resources are embedded and it
    // has no native dependencies outside Windows. Older systems can still
    // browse and restore with the working directory removed from DLL search.
    internal static void RestrictDllSearch(){
        RestrictImageLoads();
        var address=KernelAddress("SetDefaultDllDirectories");
        if(address!=IntPtr.Zero){
            var configure=(SystemSearch)Marshal.GetDelegateForFunctionPointer(address,typeof(SystemSearch));
            if(configure(0x800))return; // LOAD_LIBRARY_SEARCH_SYSTEM32
        }else{
            address=KernelAddress("SetDllDirectoryW");
            if(address==IntPtr.Zero)throw Msg.Unsupported("OS");
            var configure=(LegacySearch)Marshal.GetDelegateForFunctionPointer(address,typeof(LegacySearch));
            if(configure(String.Empty))return;
        }
        throw Msg.IO("SystemError",Marshal.GetLastWin32Error());
    }
    // Capability policy shared with the synthetic OS matrix. Actual install
    // and repair always use the current OS and exports of the loaded kernel.
    internal static bool EngineSupported(PlatformID platform,Version version,Func<string,bool> available){
        if(platform!=PlatformID.Win32NT || version==null || version<new Version(6,1,7601) || available==null)return false;
        try{
            return available("AddDllDirectory") && available("SetDefaultDllDirectories") && available("LoadLibraryExW");
        }catch(EntryPointNotFoundException){return false;}
         catch(DllNotFoundException){return false;}
         catch(BadImageFormatException){return false;}
    }
    internal static void RequireEngine(){
        var os=Environment.OSVersion;
        if(!EngineSupported(os.Platform,os.Version,name=>KernelAddress(name)!=IntPtr.Zero))throw Msg.Unsupported("OS");
    }
    public static bool Revisar(string exe){
        RequireEngine();
        string dir=Path.GetDirectoryName(exe);
        if(!Juego(dir)||!Candidato(exe,true))throw Msg.Invalid("Layout");
        if(dir.Length>175||exe.Length>220||exe.StartsWith(@"\\")||Encoding.Default.GetString(Encoding.Default.GetBytes(dir))!=dir)
            throw Msg.IO("ShortPath");
        foreach(string n in datos)if(new FileInfo(Path.Combine(dir,n)).Length==0)throw Msg.Invalid("Empty",n);
        PE(exe,false);PE(Path.Combine(dir,"binkw32.dll"),true);
        string system=Environment.SystemDirectory;
        foreach(var n in new[]{"d3d9.dll","dwmapi.dll","dxgi.dll","xinput9_1_0.dll","bcrypt.dll"})
            if(!File.Exists(Path.Combine(system,n)))throw Msg.IO("Component",n);
        return !File.Exists(Path.Combine(system,"d3dx9_43.dll"));
    }
}
}
