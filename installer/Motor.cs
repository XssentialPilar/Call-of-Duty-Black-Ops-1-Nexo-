using System;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Reflection;
using System.Security.Cryptography;
using System.Collections.Generic;
using System.Linq;
using System.Diagnostics;
using System.Threading;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
namespace Nexo {
internal class Pieza {
    internal readonly string Name,Resource,Sha;
    internal readonly long Length;
    internal readonly int Option;
    internal readonly bool Extension;
    internal readonly uint Stock;
    internal Pieza(string name,string resource,string hash,long len){
        Name=name;Resource=resource;Sha=hash;Length=len;
        Option=Packs.Index(name);
        Extension=name.Contains(@"\extensions\");
        Stock=Plan.Overlap(name);
    }
    internal void ValidateName(bool dx){
        // Only the entry point can live outside the private game directory.
        // DXSETUP's folder must be flat. In particular a damaged manifest
        // must not resolve to another drive, a stream, or a parent directory.
        if(String.IsNullOrEmpty(Name) || (dx?Name.Contains(@"\"):
           (Name!="BlackOps.exe" && !Name.StartsWith(@"NexoBO1\",StringComparison.Ordinal))))
            throw Msg.Invalid("Corrupt",Name);
        foreach(string part in Name.Split('\\')){
            if(part.Length==0 || part.IndexOfAny(Path.GetInvalidFileNameChars())>=0 ||
               part.EndsWith(".",StringComparison.Ordinal) || part.EndsWith(" ",StringComparison.Ordinal) ||
               System.Text.RegularExpressions.Regex.IsMatch(part,@"^(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$)",
                   System.Text.RegularExpressions.RegexOptions.IgnoreCase|System.Text.RegularExpressions.RegexOptions.CultureInvariant))
                throw Msg.Invalid("Corrupt",Name);
        }
    }
    // The package verifier streams more than a thousand resources. Keep
    // one bounded scratch buffer per worker instead of one per resource.
    [ThreadStatic]static byte[] scratch;
    internal void Unpack(Stream output){
        try{
            using(Stream raw=Assembly.GetExecutingAssembly().GetManifestResourceStream(Resource)){
                if(raw==null || Length<=0)throw new InvalidDataException();
                using(var data=new GZipStream(raw,CompressionMode.Decompress))
                using(var hash=SHA256.Create()){
                    byte[] buffer=scratch??(scratch=new byte[65536]);
                    long remaining=Length;
                    int n;
                    while((n=data.Read(buffer,0,buffer.Length))!=0){
                        if(n>remaining)throw new InvalidDataException();
                        remaining-=n;
                        hash.TransformBlock(buffer,0,n,buffer,0);
                        output.Write(buffer,0,n);
                    }
                    hash.TransformFinalBlock(buffer,0,0);
                    if(remaining!=0 || Plan.Hex(hash.Hash)!=Sha)throw new InvalidDataException();
                }
            }
        }catch(InvalidDataException){throw Msg.Invalid("Corrupt",Name);}
    }
    public void Extraer(string path){
        using(var output=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            Unpack(output);output.Flush(true);
        }
        if(new FileInfo(path).Length!=Length || Plan.Hash(path)!=Sha)throw Msg.Invalid("Corrupt",Name);
    }
}
internal partial class Plan {
    internal readonly string Exe,Root,Vault,Launcher;
    internal readonly bool Steam;
    internal readonly Pieza[] Files=Contents.Game;
    // Only undo our two superseded 1.0.0 JPEGs. A user replacement is
    // outside of this transaction and is never recorded as ours.
    static readonly Pieza[] Retired={
        new Pieza(@"NexoBO1\BO1-Pads\DualSenseEdge.jpg","045D350B9119F04E79AFBE9F8250A850C581A6D737ECFBEC643032BF0F652045","-",0),
        new Pieza(@"NexoBO1\BO1-Pads\DualShock4.jpg","0804F9A2B2BE68955E255244A81CD58C4700A252D82D7652CCE0252580DFC703","-",0)
    };
    string Current(int i) {
        string path=Target(i); Normal(path);
        string actual=Hash(path);
        if(Files[i].Sha=="-" && actual!=Files[i].Resource)return "-";
        return actual;
    }
    readonly string Key;
    readonly Action<Msg> Log;
    // The assembly's embedded resources never change during our lifetime.
    // Validate them once on the worker, before rollback, DX setup or writes.
    static readonly Lazy<bool> package=new Lazy<bool>(VerifyPackage);
    internal static void CheckPackage(){if(!package.Value)throw Msg.IO("Failed");}
    static readonly Lazy<bool> names=new Lazy<bool>(ValidateNames);
    static void CheckNames(){if(!names.Value)throw Msg.IO("Failed");}
    static bool ValidateNames(){
        var files=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(var f in Contents.Game.Concat(Contents.Ucrt).Concat(Retired)){
            f.ValidateName(false);
            if(!files.Add(f.Name))throw Msg.Invalid("Corrupt",f.Name);
        }
        foreach(var f in Contents.Dx){
            f.ValidateName(true);
            if(!files.Add(f.Name))throw Msg.Invalid("Corrupt",f.Name);
        }
        return true;
    }
    static bool VerifyPackage(){
        CheckNames();
        foreach(var f in Contents.Game.Concat(Contents.Ucrt).Concat(Contents.Dx))f.Unpack(Stream.Null);
        return true;
    }
    internal static string Hex(byte[] value){return BitConverter.ToString(value).Replace("-","");}
    internal static string Hash(string path){
        if(!File.Exists(path))return "-";
        using(var h=SHA256.Create())using(var file=File.OpenRead(path))return Hex(h.ComputeHash(file));
    }
    internal Plan(string exe,Action<Msg> log) {
        CheckNames(); // Restore requires safe destinations even with a damaged resource.
        if(!File.Exists(Path.Combine(Environment.SystemDirectory,"ucrtbase.dll")))
            Files=Contents.Ucrt.Concat(Contents.Game).ToArray();
        Files=Retired.Concat(Files).ToArray();
        Log=log;Exe=Disco.LocalPath(exe);Root=Path.GetDirectoryName(Exe);
        if(!Disco.Igual(Path.GetExtension(Exe),".exe"))throw Msg.Invalid("Layout");
        Steam=Disco.SteamLibrary(Root);
        Launcher=Steam?Path.Combine(Root,"NexoBO1.exe"):Exe;
        using(var h=SHA256.Create())Key=Hex(h.ComputeHash(Encoding.UTF8.GetBytes(Launcher.ToUpperInvariant()))).Substring(0,24);
#if TEST_NEXO
        Vault=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Ensayos",Key);
#else
        Vault=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"Nexo BO1\Respaldos",Key);
#endif
    }
    static string Linked(string path){
        for(string p=path;!string.IsNullOrEmpty(p);p=Path.GetDirectoryName(p)){
            try{if((File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)return p;}
            catch(FileNotFoundException){}
            catch(DirectoryNotFoundException){}
        }
        return null;
    }
    static void Normal(string path){
        var link=Linked(path);
        if(link!=null)throw Msg.IO("Linked",link);
    }
    [StructLayout(LayoutKind.Sequential)]
    struct FileInfoByHandle {
        public FileAttributes Attributes;
        public System.Runtime.InteropServices.ComTypes.FILETIME Created,Accessed,Written;
        public uint Volume,High,Low,Links,IndexHigh,IndexLow;
    }
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,ExactSpelling=true,SetLastError=true)]
    static extern SafeFileHandle CreateFileW(string file,uint access,FileShare share,IntPtr security,
        FileMode creation,uint flags,IntPtr template);
    [DllImport("kernel32.dll",ExactSpelling=true,SetLastError=true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle file,out FileInfoByHandle info);
    // Hold the verified name against replacement until the native consumer
    // returns. Inspect the exact object opened, never follow its final link.
    internal static SafeFileHandle PinPath(string path,bool directory){
        Normal(path);
        const uint openReparse=0x00200000,backupSemantics=0x02000000,read=0x80000000,traverse=0x20,readAttributes=0x80;
        var file=CreateFileW(path,directory?readAttributes|traverse:read,
            directory?FileShare.ReadWrite:FileShare.Read,IntPtr.Zero,FileMode.Open,
            openReparse|(directory?backupSemantics:0),IntPtr.Zero);
        try{
            FileInfoByHandle info;
            if(file.IsInvalid || !GetFileInformationByHandle(file,out info))
                throw Msg.IO("SystemError",Marshal.GetLastWin32Error());
            if((info.Attributes&FileAttributes.ReparsePoint)!=0)throw Msg.IO("Linked",path);
            if(((info.Attributes&FileAttributes.Directory)!=0)!=directory)throw Msg.IO("Changed",path);
            return file;
        }catch{file.Dispose();throw;}
    }
    string Target(int i){return Files[i].Name=="BlackOps.exe"?Launcher:Path.Combine(Root,Files[i].Name);}
    [UnmanagedFunctionPointer(CallingConvention.Winapi,CharSet=CharSet.Unicode)]
    delegate bool ImageName(IntPtr process,int flags,StringBuilder path,ref int size);
    void Closed(){
        foreach(var p in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(Exe)))using(p){
            try{if(!Disco.Igual(p.MainModule.FileName,Exe))continue;}catch{}
            throw Msg.IO("Quit");
        }
        if(Steam){
            foreach(var path in new[]{Launcher,Path.Combine(Root,"BlackOpsMP.exe")})
                if(File.Exists(path))using(File.Open(path,FileMode.Open,FileAccess.Read,FileShare.None)){}
        }
        // The x86 installer cannot use MainModule to identify a 64-bit
        // daemon. Match its full image path so another copy can keep running.
        var daemon=Path.Combine(Root,@"NexoBO1\bo1_spatial_daemon_x64.exe");
        IntPtr lookup=Disco.KernelAddress("QueryFullProcessImageNameW");
        if(lookup!=IntPtr.Zero){
            var imageName=(ImageName)Marshal.GetDelegateForFunctionPointer(lookup,typeof(ImageName));
            foreach(var p in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(daemon)))using(p){
                try{
                    var image=new StringBuilder(1024);int count=image.Capacity;
                    if(!imageName(p.Handle,0,image,ref count)||!Disco.Igual(daemon,image.ToString()))continue;
                }catch{continue;} // The exclusive file check below still applies.
                throw Msg.IO("Quit");
            }
        }
        foreach(var path in new[]{Exe,Path.Combine(Root,@"NexoBO1\BO1-Story.dll"),Path.Combine(Root,@"NexoBO1\BO1-Multiplayer.dll"),
                                  Path.Combine(Root,@"NexoBO1\bo1_audio_hook_x86.dll"),Path.Combine(Root,@"NexoBO1\BO1-Languages.dll"),daemon,
                                  Path.Combine(Root,@"NexoBO1\libmysofa.dll")}){
            Normal(path);
            if(File.Exists(path))using(File.Open(path,FileMode.Open,FileAccess.Read,FileShare.None)){}
        }
    }
    // Only the copy embedded in this installer may decide whether a
    // translation is redundant. Keep its verified handle open through
    // enumeration. Never load a DLL from the installation or its PATH.
    [DllImport("kernel32.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]
    static extern IntPtr LoadLibraryExW(string file,IntPtr reserved,uint flags);
    [DllImport("kernel32.dll",ExactSpelling=true,CharSet=CharSet.Ansi)]
    static extern IntPtr GetProcAddress(IntPtr module,string name);
    [DllImport("kernel32.dll",ExactSpelling=true)]
    static extern bool FreeLibrary(IntPtr module);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl,CharSet=CharSet.Unicode)]
    delegate uint InspectRetail(string root);
    internal static uint DetectRetail(string root){
        Disco.RequireEngine();
        var library=Contents.Game.Single(f=>f.Name==@"NexoBO1\BO1-Languages.dll");
        string dir=Disco.LocalPath(Path.GetTempPath());
        string path=Path.Combine(dir,"NexoBO1-locale-"+Guid.NewGuid().ToString("N")+".dll");
        using(PinPath(Path.GetDirectoryName(path),true))
            return InspectFrom(path,root,library);
    }
    static uint InspectFrom(string path,string root,Pieza library){
        Normal(path);
        // CreateNew ensures even a pre-existing random filename is never touched.
        using(var output=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            library.Unpack(output);
            output.Flush(true);
        }
        try{
            using(PinVerified(path,library)){
                IntPtr module=LoadLibraryExW(path,IntPtr.Zero,0x800u); // LOAD_LIBRARY_SEARCH_SYSTEM32
                if(module==IntPtr.Zero)throw Msg.Invalid("Corrupt",library.Name);
                try{
                    IntPtr proc=GetProcAddress(module,"NexoRetail_v1");
                    if(proc==IntPtr.Zero)throw Msg.Invalid("Corrupt",library.Name);
                    var inspect=(InspectRetail)Marshal.GetDelegateForFunctionPointer(proc,typeof(InspectRetail));
                    return inspect(root);
                }finally{FreeLibrary(module);}
            }
        }finally{
            Normal(path);
            if(File.Exists(path) && Hash(path)==library.Sha)File.Delete(path);
        }
    }
    // Keep manifest indexes stable across uninstall, a changed language
    // inventory, and interruption while installing. Neither es-419 nor
    // extensions (labels for new controls) overlap any retail content.
    internal static uint Overlap(string name){
        const string prefix=@"NexoBO1\Languages\";
        if(!name.StartsWith(prefix,StringComparison.Ordinal) || !name.EndsWith(".str",StringComparison.Ordinal))return 0;
        string[] parts=name.Substring(prefix.Length).Split('\\');
        if(parts.Length!=3 || (parts[1]!="localizedstrings" && parts[1]!="subtitles"))return 0;
        int id;
        switch(parts[0]){
            case "en-US": id=0;break;
            case "fr-FR": id=1;break;
            case "de-DE": id=3;break;
            case "it-IT": id=5;break;
            case "es-ES": id=6;break;
            case "ru-RU": id=8;break;
            case "pl-PL": id=9;break;
            case "ja-JP": id=11;break;
            default:return 0;
        }
        return 1u<<(id+(parts[1]=="subtitles"?16:0));
    }
    uint retail;
    internal int Check(out bool dx){
        Normal(Exe);Normal(Vault);
        Normal(Path.Combine(Root,"binkw32.dll"));
        dx=Disco.Revisar(Exe);
        CheckPackage();
        if(Steam){
            Normal(Launcher);
            if(Disco.OurHost(Exe))throw Msg.Invalid("SteamRestore");
            if(!Disco.Igual(Path.GetFileName(Exe),"BlackOps.exe"))throw Msg.Invalid("Layout");
            if(File.Exists(Launcher)&&!Disco.OurHost(Launcher))throw Msg.IO("Conflict",Launcher);
        }
        retail=DetectRetail(Root);
        return Inventory();
    }
    internal static FileStream PinVerified(string path,Pieza expected){
        var handle=PinPath(path,false);
        FileStream file;
        try{file=new FileStream(handle,FileAccess.Read);}
        catch{handle.Dispose();throw;}
        try{
            using(var sha=SHA256.Create()){
                if(file.Length!=expected.Length || Hex(sha.ComputeHash(file))!=expected.Sha)
                    throw Msg.Invalid("Corrupt",expected.Name);
            }
            return file;
        }catch{file.Dispose();throw;}
    }
    void DirectX(){
        string dir=Path.Combine(Disco.LocalPath(Path.GetTempPath()),"Nexo-DX-"+Guid.NewGuid().ToString("N"));
        Normal(dir);Directory.CreateDirectory(dir);Normal(dir);
        try{using(PinPath(dir,true))RunDirectX(dir);}
        finally{try{Normal(dir);Directory.Delete(dir);}catch{}}
    }
    void RunDirectX(string dir){
        var held=new List<FileStream>();
        try{
            // Do not leave a gap between the final hash check and elevated
            // DXSETUP. Hold the verified EXE, DLLs and cabinets read-only.
            foreach(var f in Contents.Dx){
                string path=Path.Combine(dir,f.Name);
                f.Extraer(path);
                held.Add(PinVerified(path,f));
            }
            Normal(dir);
            if(Directory.GetFileSystemEntries(dir).Length!=held.Count)throw Msg.IO("Changed",dir);
            Log(new Msg("RunningDx"));
            using(var p=Process.Start(new ProcessStartInfo(Path.Combine(dir,"DXSETUP.exe"),"/silent"){WorkingDirectory=dir,UseShellExecute=true,Verb="runas"})){
                p.WaitForExit();
                if(p.ExitCode!=0 || Disco.Revisar(Exe))throw Msg.IO("FailedDx",p.ExitCode);
            }
        }finally{
            // Only release files successfully staged and still identical to
            // our own resources. Unknown files in this directory are not ours.
            foreach(var stream in held)stream.Dispose();
            foreach(var f in Contents.Dx.Take(held.Count))try{
                string path=Path.Combine(dir,f.Name);
                Normal(path);if(Hash(path)==f.Sha)File.Delete(path);
            }catch{}
        }
    }
    internal string Latest(){
        Normal(Vault);
        if(!Directory.Exists(Vault))return null;
        foreach(var d in Directory.GetDirectories(Vault).OrderByDescending(d=>d)){
            Normal(d);
            if(File.Exists(Path.Combine(d,"plan"))&&!File.Exists(Path.Combine(d,"restaurado")))return d;
        }
        return null;
    }
    static void Durable(string file,string text){
        using(var fs=new FileStream(file,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            byte[] data=Encoding.UTF8.GetBytes(text);fs.Write(data,0,data.Length);fs.Flush(true);
        }
    }
    static void Copy(string from,string to,string expected){
        using(var input=File.OpenRead(from))using(var output=new FileStream(to,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            input.CopyTo(output);output.Flush(true);
        }
        if(Hash(to)!=expected)throw Msg.IO("CopyMismatch",from);
    }
    string Temp(string target){return Path.Combine(Path.GetDirectoryName(target),".nexo-"+Guid.NewGuid().ToString("N")+".tmp");}
    [UnmanagedFunctionPointer(CallingConvention.Winapi,CharSet=CharSet.Unicode,SetLastError=true)]
    delegate bool MoveFile(string from,string to,int flags);
    static void Swap(string tmp,string path){
        var fs=new DriveInfo(Path.GetPathRoot(path)).DriveFormat;
        if(Disco.Igual(fs,"NTFS")||Disco.Igual(fs,"ReFS"))File.Replace(tmp,path,null);
        else {
            var address=Disco.KernelAddress("MoveFileExW");
            if(address==IntPtr.Zero)throw Msg.Unsupported("OS");
            var move=(MoveFile)Marshal.GetDelegateForFunctionPointer(address,typeof(MoveFile));
            if(!move(tmp,path,1|8))throw Msg.IO("WriteFailed",path,Marshal.GetLastWin32Error());
        }
    }
    void Write(int i,string prev,string next,string source){
        string path=Target(i);
        Normal(path);Directory.CreateDirectory(Path.GetDirectoryName(path));
        string tmp=Temp(path);
        try{
            if(next!="-"){
                if(source==null)Files[i].Extraer(tmp);else Copy(source,tmp,next);
            }
            Normal(path);
            if(Hash(path)!=prev)throw Msg.IO("Changed",path);
            if(next=="-")File.Delete(path);
            else if(prev=="-")File.Move(tmp,path);
            else {
                Swap(tmp,path);
            }
            if(Hash(path)!=next)throw Msg.IO("VerifyFailed",path);
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    string[] Leer(string save){
        string plan=Path.Combine(save,"plan");
        Normal(save);Normal(plan);
        // Fixed number of SHA-256 pairs plus the path of the selected EXE.
        if(new FileInfo(plan).Length>2048+Files.Length*132)throw Msg.Invalid("WrongBackup");
        var rows=File.ReadAllLines(plan);
        if(rows.Length!=Files.Length+1 || !Disco.Igual(rows[0],Exe))throw Msg.Invalid("WrongBackup");
        var old=new string[Files.Length];
        for(int i=0;i<old.Length;i++){
            var pair=rows[i+1].Split('|');
            if(pair.Length!=2 || pair[1]!=Files[i].Sha)throw Msg.IO("WrongSetup");
            old[i]=pair[0];
            if(old[i]=="*"){
                if(Files[i].Option<0 && Files[i].Stock==0)throw Msg.IO("Unexpected");
                continue;
            }
            if(Files[i].Sha=="-" && old[i]!="-" && old[i]!=Files[i].Resource)
                throw Msg.IO("Unexpected");
            if(old[i]!="-" && old[i]!=pair[1]){
                string src=Path.Combine(save,i+".bin");Normal(src);
                if(Hash(src)!=old[i])throw Msg.IO("BackupFailed",src);
            }
        }
        return old;
    }
    // UI-only identifiers are valid in NEXO. A previous player may need its
    // original T5 header. Restore that header only when the installed game
    // actually wrote a NEXO section and retain subsequent WIN_* edits.
    void SaveLanguageHeader(string save){
        string target=Path.Combine(Root,"localization.txt");
        Normal(target);
        if(!File.Exists(target)||new FileInfo(target).Length>8191)return;
        string before=Hash(target);
        Copy(target,Path.Combine(save,"locale.bin"),before);
        Durable(Path.Combine(save,"locale.sha"),before);
    }
    void RestoreLanguageHeader(string save){
        string target=Path.Combine(Root,"localization.txt");
        string original=Path.Combine(save,"locale.bin"),digest=Path.Combine(save,"locale.sha");
        Normal(target);Normal(original);Normal(digest);
        if(!File.Exists(original)||!File.Exists(target)||new FileInfo(target).Length>8191)return;
        if(!File.Exists(digest)||new FileInfo(digest).Length!=64||new FileInfo(original).Length>8191||
           File.ReadAllText(digest)!=Hash(original))throw Msg.IO("BackupFailed",original);
        // Latin-1 makes this splice byte-preserving even for multi-byte strings.
        var bytes=Encoding.GetEncoding(28591);
        string prev=bytes.GetString(File.ReadAllBytes(original));
        if(prev.Contains("// [NEXO.Languages]"))return;
        var first=System.Text.RegularExpressions.Regex.Match(prev,
            @"\A(?:\xEF\xBB\xBF)?(?:english|french|frenchcan|german|austrian|italian|spanish|british|russian|polish|korean|japanese|czech|fulljap)(?:\r\n|\r|\n)",
            System.Text.RegularExpressions.RegexOptions.IgnoreCase|System.Text.RegularExpressions.RegexOptions.CultureInvariant);
        if(!first.Success)return;
        string before=Hash(target),now=bytes.GetString(File.ReadAllBytes(target));
        const string field=@"[A-Za-z0-9-]{1,32}(?:\r\n|\r|\n)";
        var active=System.Text.RegularExpressions.Regex.Match(now,@"\A(?:\xEF\xBB\xBF)?"+field+
            @"// \[NEXO\.Languages\](?:\r\n|\r|\n)// Voices="+field+"// GameText="+field+"// Subtitles="+field+
            @"// \[/NEXO\.Languages\](?:\r\n|\r|\n)");
        if(!active.Success)return;
        string tmp=Temp(target);
        try{
            byte[] data=bytes.GetBytes(first.Value+now.Substring(active.Length));
            using(var f=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                f.Write(data,0,data.Length);f.Flush(true);
            }
            Normal(target);Normal(tmp);
            if(Hash(target)!=before)throw Msg.IO("Changed",target);
            string next=Hash(tmp);
            Swap(tmp,target);
            if(Hash(target)!=next)throw Msg.IO("VerifyFailed",target);
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    void Undo(string save){
        string[] old=Leer(save);
        for(int i=0;i<old.Length;i++){
            if(old[i]=="*" || old[i]==Files[i].Sha)continue;
            Normal(Target(i));
            string hash=Hash(Target(i));
            if(hash!=old[i] && hash!=Files[i].Sha)throw Msg.IO("Conflict",Target(i));
        }
        if(File.Exists(Path.Combine(save,"completo")))RestoreLanguageHeader(save);
        for(int i=old.Length-1;i>=0;i--){
            if(old[i]!="*" && old[i]!=Files[i].Sha && Hash(Target(i))!=old[i])
                Write(i,Files[i].Sha,old[i],Path.Combine(save,i+".bin"));
        }
        // User layouts and calibration live alongside bundled presets. Never
        // recurse or traverse junctions, including junctions in a parent path.
        var languages=Files.Where((f,i)=>old[i]!="*" && f.Name.StartsWith(@"NexoBO1\Languages\",StringComparison.Ordinal))
                           .Select(f=>Path.GetDirectoryName(f.Name)).Distinct().ToArray();
        var privateFolders=new[]{@"NexoBO1\Languages",@"NexoBO1\BO1-Pads",@"NexoBO1\config\custom_layouts",@"NexoBO1\config","NexoBO1"};
        foreach(var dir in languages.Concat(languages.Select(p=>Path.GetDirectoryName(p)).Distinct()).Concat(privateFolders)){
            string p=Path.Combine(Root,dir);
            if(Directory.Exists(p)&&Linked(p)==null&&!Directory.EnumerateFileSystemEntries(p).Any())Directory.Delete(p,false);
        }
        Durable(Path.Combine(save,"restaurado"),"OK");
    }
    public Msg Run(bool restore,bool allowDx){
        // Do not even start automatic rollback or prerequisites on an
        // unsupported OS. Explicitly restoring a backup needs no game DLLs.
        if(!restore){Disco.RequireEngine();CheckPackage();}
        using(var mutex=new Mutex(false,@"Local\NexoBO1-"+Key)){
            bool acquired=false;
            try{
                try{acquired=mutex.WaitOne(0);}catch(AbandonedMutexException){acquired=true;}
                if(!acquired)throw Msg.IO("Busy");
                Normal(Exe);Normal(Vault);Closed();
                string last=Latest();
                if(restore){
                    if(last==null)throw Msg.IO("NoBackup");
                    Log(new Msg("CheckBackup"));Undo(last);
                    return new Msg("Restored");
                }
                if(last!=null&&!File.Exists(Path.Combine(last,"completo"))){
                    Log(new Msg("Recovering"));Undo(last);
                }
                bool dx;int pending=Check(out dx);
                if(dx&&!allowDx)throw Msg.IO("NeedDx");
                if(dx)DirectX();
                if(pending==0)return new Msg("Match");
                Closed();
                uint expectedRetail=retail;
                // Take hashes from this locked preflight, never from the UI.
                // Copy and Write independently check each changed file again.
                string[] old=Enumerable.Range(0,Files.Length).Select(i=>Omit(i)?"*":inspected[i]).ToArray();
                long backup=Enumerable.Range(0,Files.Length).Where(i=>old[i]!="*"&&old[i]!="-"&&old[i]!=Files[i].Sha).Sum(i=>new FileInfo(Target(i)).Length);
                var gameDrive=new DriveInfo(Path.GetPathRoot(Root));
                var vaultDrive=new DriveInfo(Path.GetPathRoot(Vault));
                if(gameDrive.AvailableFreeSpace<Files.Where((f,i)=>old[i]!="*" && old[i]!=f.Sha).Sum(f=>f.Length)+10485760L+(gameDrive.Name==vaultDrive.Name?backup:0)||
                   vaultDrive.AvailableFreeSpace<backup+2097152L)throw Msg.IO("Space");
                string probe=Temp(Exe);Durable(probe,"");File.Delete(probe);
                string save=Path.Combine(Vault,DateTime.UtcNow.ToString("yyyyMMddHHmmssfffffff")+"-"+Guid.NewGuid().ToString("N").Substring(0,6));
                Directory.CreateDirectory(save);Normal(save);
                Log(new Msg("BackingUp"));
                var manifest=new StringBuilder().AppendLine(Exe);
                for(int i=0;i<Files.Length;i++){
                    if(old[i]!="*" && old[i]!="-" && old[i]!=Files[i].Sha)Copy(Target(i),Path.Combine(save,i+".bin"),old[i]);
                    manifest.AppendLine(old[i]+"|"+Files[i].Sha);
                }
                // A language-only repair must never roll back the user's
                // independent in-game preferences on undo.
                if(Files.Where((f,i)=>f.Name=="BlackOps.exe" && old[i]!=f.Sha).Any())
                    SaveLanguageHeader(save);
                Durable(Path.Combine(save,"plan.tmp"),manifest.ToString());
                File.Move(Path.Combine(save,"plan.tmp"),Path.Combine(save,"plan"));
                try{
                    Leer(save);Closed();
                    for(int i=0;i<Files.Length;i++){
                        if(old[i]=="*" || old[i]==Files[i].Sha)continue;
                        Log(new Msg(Files[i].Sha=="-"?"Removing":"Writing",Path.GetFileName(Target(i))));
                        Write(i,old[i],Files[i].Sha,null);
#if TEST_NEXO
                        if(Environment.GetEnvironmentVariable("NEXO_FALLO")==i.ToString())throw new IOException("Fallo de ensayo");
#endif
                    }
                    if(Check(out dx)!=0||dx||expectedRetail!=retail)throw Msg.IO("Failed");
                    Durable(Path.Combine(save,"completo"),"OK");
                }catch(Exception original){
                    try{Undo(save);}catch(Exception err){throw Msg.IO("Rollback",Msg.Reason(original),save,Msg.Reason(err));}
                    throw;
                }
                return Steam?new Msg("SteamLaunch"):new Msg("Done",Path.GetFileName(Exe));
            }finally{if(acquired)mutex.ReleaseMutex();}
        }
    }
}
}
