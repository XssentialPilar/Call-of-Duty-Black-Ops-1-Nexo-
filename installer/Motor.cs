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
namespace Nexo {
internal class Pieza {
    internal readonly string Name,Resource,Sha;
    internal readonly long Length;
    internal Pieza(string name,string resource,string hash,long len){Name=name;Resource=resource;Sha=hash;Length=len;}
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
    internal void Unpack(Stream output){
        try{
            using(Stream raw=Assembly.GetExecutingAssembly().GetManifestResourceStream(Resource)){
                if(raw==null || Length<=0)throw new InvalidDataException();
                using(var data=new GZipStream(raw,CompressionMode.Decompress))
                using(var hash=SHA256.Create()){
                    byte[] buffer=new byte[65536];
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
internal class Plan {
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
    static void CheckNames(){
        var files=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(var f in Contents.Game.Concat(Contents.Ucrt).Concat(Retired)){
            f.ValidateName(false);
            if(!files.Add(f.Name))throw Msg.Invalid("Corrupt",f.Name);
        }
        foreach(var f in Contents.Dx){
            f.ValidateName(true);
            if(!files.Add(f.Name))throw Msg.Invalid("Corrupt",f.Name);
        }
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
                                  Path.Combine(Root,@"NexoBO1\bo1_audio_hook_x86.dll"),daemon,
                                  Path.Combine(Root,@"NexoBO1\libmysofa.dll")}){
            Normal(path);
            if(File.Exists(path))using(File.Open(path,FileMode.Open,FileAccess.Read,FileShare.None)){}
        }
    }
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
        int pending=0;
        for(int i=0;i<Files.Length;i++){
            string path=Target(i);Normal(path);
            if(Directory.Exists(path))throw Msg.IO("Folder",path);
            if(Current(i)!=Files[i].Sha)pending++;
        }
        return pending;
    }
    internal static FileStream PinVerified(string path,Pieza expected){
        Normal(path);
        var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read);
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
            foreach(var stream in held)stream.Dispose();
            foreach(var f in Contents.Dx)try{
                string path=Path.Combine(dir,f.Name);
                Normal(path);File.Delete(path);
            }catch{}
            try{Normal(dir);Directory.Delete(dir);}catch{}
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
                var fs=new DriveInfo(Path.GetPathRoot(path)).DriveFormat;
                if(Disco.Igual(fs,"NTFS")||Disco.Igual(fs,"ReFS"))File.Replace(tmp,path,null);
                else {
                    var address=Disco.KernelAddress("MoveFileExW");
                    if(address==IntPtr.Zero)throw Msg.Unsupported("OS");
                    var move=(MoveFile)Marshal.GetDelegateForFunctionPointer(address,typeof(MoveFile));
                    if(!move(tmp,path,1|8))throw Msg.IO("WriteFailed",path,Marshal.GetLastWin32Error());
                }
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
            if(Files[i].Sha=="-" && old[i]!="-" && old[i]!=Files[i].Resource)
                throw Msg.IO("Unexpected");
            if(old[i]!="-" && old[i]!=pair[1]){
                string src=Path.Combine(save,i+".bin");Normal(src);
                if(Hash(src)!=old[i])throw Msg.IO("BackupFailed",src);
            }
        }
        return old;
    }
    void Undo(string save){
        string[] old=Leer(save);
        for(int i=0;i<old.Length;i++){
            Normal(Target(i));
            if(old[i]==Files[i].Sha)continue;
            string hash=Hash(Target(i));
            if(hash!=old[i] && hash!=Files[i].Sha)throw Msg.IO("Conflict",Target(i));
        }
        for(int i=old.Length-1;i>=0;i--){
            if(old[i]!=Files[i].Sha && Hash(Target(i))!=old[i])
                Write(i,Files[i].Sha,old[i],Path.Combine(save,i+".bin"));
        }
        // User layouts and calibration live alongside bundled presets. Never
        // recurse or traverse junctions, including junctions in a parent path.
        foreach(var dir in new[]{@"NexoBO1\BO1-Pads",@"NexoBO1\config\custom_layouts",@"NexoBO1\config","NexoBO1"}){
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
                string[] old=Enumerable.Range(0,Files.Length).Select(i=>Current(i)).ToArray();
                long backup=Enumerable.Range(0,Files.Length).Where(i=>old[i]!="-"&&old[i]!=Files[i].Sha).Sum(i=>new FileInfo(Target(i)).Length);
                var gameDrive=new DriveInfo(Path.GetPathRoot(Root));
                var vaultDrive=new DriveInfo(Path.GetPathRoot(Vault));
                if(gameDrive.AvailableFreeSpace<Files.Sum(f=>f.Length)+10485760L+(gameDrive.Name==vaultDrive.Name?backup:0)||
                   vaultDrive.AvailableFreeSpace<backup+2097152L)throw Msg.IO("Space");
                string probe=Temp(Exe);Durable(probe,"");File.Delete(probe);
                string save=Path.Combine(Vault,DateTime.UtcNow.ToString("yyyyMMddHHmmssfffffff")+"-"+Guid.NewGuid().ToString("N").Substring(0,6));
                Directory.CreateDirectory(save);Normal(save);
                Log(new Msg("BackingUp"));
                var manifest=new StringBuilder().AppendLine(Exe);
                for(int i=0;i<Files.Length;i++){
                    if(old[i]!="-" && old[i]!=Files[i].Sha)Copy(Target(i),Path.Combine(save,i+".bin"),old[i]);
                    manifest.AppendLine(old[i]+"|"+Files[i].Sha);
                }
                Durable(Path.Combine(save,"plan.tmp"),manifest.ToString());
                File.Move(Path.Combine(save,"plan.tmp"),Path.Combine(save,"plan"));
                try{
                    Leer(save);Closed();
                    for(int i=0;i<Files.Length;i++){
                        if(old[i]==Files[i].Sha)continue;
                        Log(new Msg(Files[i].Sha=="-"?"Removing":"Writing",Path.GetFileName(Target(i))));
                        Write(i,old[i],Files[i].Sha,null);
#if TEST_NEXO
                        if(Environment.GetEnvironmentVariable("NEXO_FALLO")==i.ToString())throw new IOException("Fallo de ensayo");
#endif
                    }
                    if(Check(out dx)!=0||dx)throw Msg.IO("Failed");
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
