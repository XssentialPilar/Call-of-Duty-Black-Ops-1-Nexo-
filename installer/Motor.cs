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
    internal string Name,Resource,Sha;
    internal long Length;
    internal Pieza(string name,string resource,string hash,long len){Name=name;Resource=resource;Sha=hash;Length=len;}
    public void Extraer(string path){
        using(Stream raw=Assembly.GetExecutingAssembly().GetManifestResourceStream(Resource))
        using(var data=new GZipStream(raw,CompressionMode.Decompress))
        using(var output=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            data.CopyTo(output); output.Flush(true);
        }
        if(new FileInfo(path).Length!=Length || Plan.Hash(path)!=Sha)throw new InvalidDataException("Contenido dañado. "+Name);
    }
}
internal class Plan {
    internal readonly string Exe,Root,Vault;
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
    readonly Action<string> Log;
    internal static string Hex(byte[] value){return BitConverter.ToString(value).Replace("-","");}
    internal static string Hash(string path){
        if(!File.Exists(path))return "-";
        using(var h=SHA256.Create())using(var file=File.OpenRead(path))return Hex(h.ComputeHash(file));
    }
    internal Plan(string exe,Action<string> log) {
        if(!File.Exists(Path.Combine(Environment.SystemDirectory,"ucrtbase.dll")))
            Files=Contents.Ucrt.Concat(Contents.Game).ToArray();
        Files=Retired.Concat(Files).ToArray();
        Log=log;Exe=Path.GetFullPath(exe);Root=Path.GetDirectoryName(Exe);
        using(var h=SHA256.Create())Key=Hex(h.ComputeHash(Encoding.UTF8.GetBytes(Exe.ToUpperInvariant()))).Substring(0,24);
#if TEST_NEXO
        Vault=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Ensayos",Key);
#else
        Vault=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"Nexo BO1\Respaldos",Key);
#endif
    }
    static void Normal(string path){
        for(string p=path;!string.IsNullOrEmpty(p);p=Path.GetDirectoryName(p)){
            if((File.Exists(p)||Directory.Exists(p))&&(File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)
                throw new IOException("Ruta enlazada. Selecciona la carpeta física del juego. "+p);
        }
    }
    string Target(int i){return Files[i].Name=="BlackOps.exe"?Exe:Path.Combine(Root,Files[i].Name);}
    void Closed(){
        foreach(var p in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(Exe)))using(p){
            try{if(!Disco.Igual(p.MainModule.FileName,Exe))continue;}catch{}
            throw new IOException("Guarda la partida y cierra el juego antes de continuar.");
        }
        foreach(var name in new[]{"BO1-Story.dll","BO1-Multiplayer.dll",Path.GetFileName(Exe)}){
            string path=Disco.Igual(name,Path.GetFileName(Exe))?Exe:Path.Combine(Root,"NexoBO1",name);
            if(File.Exists(path))using(File.Open(path,FileMode.Open,FileAccess.Read,FileShare.None)){}
        }
    }
    internal int Check(out bool dx){
        Normal(Exe);Normal(Vault);
        dx=Disco.Revisar(Exe);
        int pending=0;
        for(int i=0;i<Files.Length;i++){
            string path=Target(i);Normal(path);
            if(Directory.Exists(path))throw new IOException("Ya existe una carpeta con el nombre "+path);
            if(Current(i)!=Files[i].Sha)pending++;
        }
        return pending;
    }
    void DirectX(){
        string dir=Path.Combine(Path.GetTempPath(),"Nexo-DX-"+Guid.NewGuid().ToString("N"));
        Normal(dir);Directory.CreateDirectory(dir);
        try{
            foreach(var f in Contents.Dx)f.Extraer(Path.Combine(dir,f.Name));
            Log("Instalando DirectX 9 de Microsoft…");
            using(var p=Process.Start(new ProcessStartInfo(Path.Combine(dir,"DXSETUP.exe"),"/silent"){WorkingDirectory=dir,UseShellExecute=true,Verb="runas"})){
                p.WaitForExit();
                if(p.ExitCode!=0 || Disco.Revisar(Exe))throw new IOException("DirectX no finalizó. Reinicia Windows y vuelve a comprobar. Código "+p.ExitCode);
            }
        }finally{
            foreach(var f in Contents.Dx)try{File.Delete(Path.Combine(dir,f.Name));}catch{}
            try{Directory.Delete(dir);}catch{}
        }
    }
    internal string Latest(){
        if(!Directory.Exists(Vault))return null;
        return Directory.GetDirectories(Vault).OrderByDescending(d=>d).FirstOrDefault(d=>File.Exists(Path.Combine(d,"plan"))&&!File.Exists(Path.Combine(d,"restaurado")));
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
        if(Hash(to)!=expected)throw new IOException("La copia no coincide con el original. "+from);
    }
    string Temp(string target){return Path.Combine(Path.GetDirectoryName(target),".nexo-"+Guid.NewGuid().ToString("N")+".tmp");}
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool MoveFileEx(string from,string to,int flags);
    void Write(int i,string prev,string next,string source){
        string path=Target(i);
        Normal(path);Directory.CreateDirectory(Path.GetDirectoryName(path));
        string tmp=Temp(path);
        try{
            if(next!="-"){
                if(source==null)Files[i].Extraer(tmp);else Copy(source,tmp,next);
            }
            Normal(path);
            if(Hash(path)!=prev)throw new IOException("Cambio externo en "+path);
            if(next=="-")File.Delete(path);
            else if(prev=="-")File.Move(tmp,path);
            else {
                var fs=new DriveInfo(Path.GetPathRoot(path)).DriveFormat;
                if(Disco.Igual(fs,"NTFS")||Disco.Igual(fs,"ReFS"))File.Replace(tmp,path,null);
                else if(!MoveFileEx(tmp,path,1|8))
                    throw new IOException("No se pudo reemplazar "+path+" ("+Marshal.GetLastWin32Error()+")");
            }
            if(Hash(path)!=next)throw new IOException("No se pudo verificar "+path);
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    string[] Leer(string save){
        Normal(save);Normal(Path.Combine(save,"plan"));
        var rows=File.ReadAllLines(Path.Combine(save,"plan"));
        if(rows.Length!=Files.Length+1 || !Disco.Igual(rows[0],Exe))throw new InvalidDataException("Respaldo para otra instalación.");
        var old=new string[Files.Length];
        for(int i=0;i<old.Length;i++){
            var pair=rows[i+1].Split('|');
            if(pair.Length!=2 || pair[1]!=Files[i].Sha)throw new IOException("Usa el instalador que creó esta copia.");
            old[i]=pair[0];
            if(Files[i].Sha=="-" && old[i]!="-" && old[i]!=Files[i].Resource)
                throw new IOException("Respaldo de diagrama ajeno a Nexo.");
            if(old[i]!="-" && old[i]!=pair[1]){
                string src=Path.Combine(save,i+".bin");Normal(src);
                if(Hash(src)!=old[i])throw new IOException("No se pudo validar el respaldo "+src);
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
            if(hash!=old[i] && hash!=Files[i].Sha)throw new IOException("Archivo modificado fuera de Nexo. Se conserva "+Target(i));
        }
        for(int i=old.Length-1;i>=0;i--){
            if(old[i]!=Files[i].Sha && Hash(Target(i))!=old[i])
                Write(i,Files[i].Sha,old[i],Path.Combine(save,i+".bin"));
        }
        foreach(var dir in new[]{@"NexoBO1\BO1-Pads","NexoBO1"}){
            string p=Path.Combine(Root,dir);
            if(Directory.Exists(p)&&!Directory.EnumerateFileSystemEntries(p).Any())Directory.Delete(p);
        }
        Durable(Path.Combine(save,"restaurado"),"OK");
    }
    public string Run(bool restore,bool allowDx){
        using(var mutex=new Mutex(false,@"Local\NexoBO1-"+Key)){
            bool acquired=false;
            try{
                try{acquired=mutex.WaitOne(0);}catch(AbandonedMutexException){acquired=true;}
                if(!acquired)throw new IOException("Hay otra operación en esta instalación.");
                Normal(Exe);Normal(Vault);Closed();
                string last=Latest();
                if(restore){
                    if(last==null)throw new IOException("No hay una copia anterior para este ejecutable.");
                    Log("Verificando la copia anterior…");Undo(last);
                    return "Restauración completada. Se conservaron tus partidas.";
                }
                if(last!=null&&!File.Exists(Path.Combine(last,"completo"))){
                    Log("Recuperando una operación interrumpida…");Undo(last);
                }
                bool dx;int pending=Check(out dx);
                if(dx&&!allowDx)throw new IOException("Falta DirectX 9. Vuelve a comprobar.");
                if(dx)DirectX();
                if(pending==0)return "La instalación ya coincide con Nexo BO1 1.0.1.";
                Closed();
                string[] old=Enumerable.Range(0,Files.Length).Select(i=>Current(i)).ToArray();
                long backup=Enumerable.Range(0,Files.Length).Where(i=>old[i]!="-"&&old[i]!=Files[i].Sha).Sum(i=>new FileInfo(Target(i)).Length);
                var gameDrive=new DriveInfo(Path.GetPathRoot(Root));
                var vaultDrive=new DriveInfo(Path.GetPathRoot(Vault));
                if(gameDrive.AvailableFreeSpace<Files.Sum(f=>f.Length)+10485760L+(gameDrive.Name==vaultDrive.Name?backup:0)||
                   vaultDrive.AvailableFreeSpace<backup+2097152L)throw new IOException("Falta espacio para el respaldo o la instalación.");
                string probe=Temp(Exe);Durable(probe,"");File.Delete(probe);
                string save=Path.Combine(Vault,DateTime.UtcNow.ToString("yyyyMMddHHmmssfffffff")+"-"+Guid.NewGuid().ToString("N").Substring(0,6));
                Directory.CreateDirectory(save);Normal(save);
                Log("Guardando el ejecutable y los archivos que cambiarán…");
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
                        Log((Files[i].Sha=="-"?"Retirando ":"Instalando ")+Path.GetFileName(Target(i))+"…");
                        Write(i,old[i],Files[i].Sha,null);
#if TEST_NEXO
                        if(Environment.GetEnvironmentVariable("NEXO_FALLO")==i.ToString())throw new IOException("Fallo de ensayo");
#endif
                    }
                    if(Check(out dx)!=0||dx)throw new IOException("No se pudo validar la instalación.");
                    Durable(Path.Combine(save,"completo"),"OK");
                }catch(Exception original){
                    try{Undo(save);}catch(Exception err){throw new IOException(original.Message+" · Respaldo en "+save+" · "+err.Message);}
                    throw;
                }
                return "Instalación verificada. Abre "+Path.GetFileName(Exe)+" con tu acceso directo habitual.";
            }finally{if(acquired)mutex.ReleaseMutex();}
        }
    }
}
}
