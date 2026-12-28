#if TEST_NEXO
using System;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;

namespace Nexo {
internal static class AudioTests {
    static void Require(bool ok,string reason){
        if(!ok)throw new Exception("Audio: "+reason);
    }
    internal static void Run(){
        string area=Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,@"..\Control Final"));
        string exe=Path.Combine(area,"Mi Black Ops.exe");
        string root=Path.Combine(area,"NexoBO1");
        string config=Path.Combine(root,"config");
        string layouts=Path.Combine(config,"custom_layouts");
        string daemon=Path.Combine(root,"bo1_spatial_daemon_x64.exe");
        Require(File.Exists(Path.Combine(area,"entorno.test")) && File.Exists(exe) &&
                !Directory.Exists(root) && !File.Exists(root),"se requiere el entorno de ensayo restaurado");
        int messages=0;
        var plan=new Plan(exe,x=>{messages++;});
        bool dx;
        Require(plan.Latest()==null && plan.Check(out dx)>0 && !dx,"estado inicial");
        string original=Plan.Hash(exe);
        plan.Run(false,false);
        string save=plan.Latest(),installed=Plan.Hash(exe);
        Require(save!=null && File.Exists(daemon) && plan.Check(out dx)==0,"daemon incluido");

        // Simulate a reader of the installed executable without starting it.
        // A plain hash/read still works. The exclusive preflight must fail
        // before the first restore message or any change to the installation.
        bool blocked=false;
        messages=0;
        using(File.Open(daemon,FileMode.Open,FileAccess.Read,FileShare.Read)){
            try{plan.Run(true,false);}
            catch(IOException err){
                if(Marshal.GetHRForException(err)!=unchecked((int)0x80070020))throw;
                blocked=true;
            }
        }
        Require(blocked && messages==0 && plan.Latest()==save && Plan.Hash(exe)==installed &&
                plan.Check(out dx)==0,"el bloqueo debe impedir la restauracion sin cambios");
        Console.WriteLine("OK bloqueo del daemon antes de restaurar");

        Directory.CreateDirectory(layouts);
        string custom=Path.Combine(layouts,"personal-"+Guid.NewGuid().ToString("N")+".json");
        using(var stream=new FileStream(custom,FileMode.CreateNew,FileAccess.Write))
        using(var writer=new StreamWriter(stream))writer.Write("{\"preset\":\"personal\"}");
        string hash=Plan.Hash(custom);
        plan.Run(true,false);
        Require(Plan.Hash(exe)==original && !File.Exists(daemon) && plan.Latest()==null &&
                hash!="-" && Plan.Hash(custom)==hash,"restauracion y configuracion personal");
        Console.WriteLine("OK restauracion conserva el perfil de audio personal");

        // Only the unique test marker and empty directories we created.
        File.Delete(custom);
        foreach(string path in new[]{layouts,config,root}){
            Require(!Directory.EnumerateFileSystemEntries(path).Any(),"archivo inesperado en "+path);
            Directory.Delete(path,false);
        }
    }
}
}
#endif
