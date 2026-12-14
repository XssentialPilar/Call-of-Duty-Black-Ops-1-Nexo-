using System;
using System.Linq;
using System.IO;
using System.Reflection;
using System.Collections.Generic;
using System.Windows.Forms;
using System.Drawing;
namespace Nexo{
internal class Ensayar {
    static void Assert(bool ok,string reason){if(!ok)throw new Exception(reason);Console.WriteLine("OK "+reason);}
    [STAThread] static void Main(){
        string area=Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,@"..\Control Final"));
        if(!File.Exists(Path.Combine(area,"entorno.test")))throw new Exception("Ensayo");
        var detect=Disco.Buscar(false,x=>{},()=>false);
        Console.WriteLine(String.Join(Environment.NewLine,detect));
        Assert(detect.Any(p=>p.EndsWith(@"\Call of Duty - Black Ops\BlackOps.exe")),"deteccion local");
        if(Environment.GetEnvironmentVariable("NEXO_PREVIEW")==null){
        string file=Path.Combine(area,"Mi Black Ops.exe");
        var prueba=new Plan(file,x=>{});
        if(prueba.Latest()!=null)prueba.Run(true,false);
        var vdf=Path.Combine(area,"steamapps");Directory.CreateDirectory(vdf);
        File.WriteAllText(Path.Combine(vdf,"libraryfolders.vdf"),"\"libraryfolders\"\n{\n\"1\"\n{\n\"path\" \"F:\\\\Juegos\\\\SteamLibrary\"\n}\n}");
        Assert(Disco.SteamDirs(area).Contains(@"F:\Juegos\SteamLibrary"),"VDF bibliotecas secundarias");
        foreach(var part in Contents.Dx.Concat(Contents.Ucrt)){
            var tmp=Path.Combine(area,"componente.bin");
            part.Extraer(tmp);File.Delete(tmp);
        }
        Plan plan=new Plan(file,x=>{});
        bool dx;
        int total=plan.Check(out dx);
        Assert(!dx && total==Contents.Game.Length,"dependencias y video");
        string sha=Plan.Hash(file);
        string otro=Path.Combine(area,"Call of Duty\uff1a Black Ops.exe");
        File.Copy(file,otro,true);
        try{
            var ren=new Plan(otro,x=>{});
            ren.Run(false,false);
            Assert(ren.Check(out dx)==0 && Plan.Hash(file)==sha,"nombre Unicode y segunda copia intacta");
            ren.Run(true,false);
            Assert(Plan.Hash(otro)==sha,"recuperacion Unicode");
        }finally{File.Delete(otro);}
        using(var locked=File.Open(file,FileMode.Open,FileAccess.Read,FileShare.None)){
            bool refused=false;
            try{plan.Run(false,false);}catch(IOException){refused=true;}
            Assert(refused,"archivo ocupado");
        }
        Environment.SetEnvironmentVariable("NEXO_FALLO","9");
        try{plan.Run(false,false);throw new Exception("No se simulo el fallo");}catch(IOException e){Console.WriteLine(e.Message);}
        Assert(Plan.Hash(file)==sha && plan.Check(out dx)==Contents.Game.Length && !Directory.Exists(Path.Combine(area,"NexoBO1")),"reversion al interrumpir la copia");
        Environment.SetEnvironmentVariable("NEXO_FALLO",null);
        string pads=Path.Combine(area,@"NexoBO1\BO1-Pads");
        Directory.CreateDirectory(pads);
        string owned=Path.Combine(pads,"DualShock4.jpg"),custom=Path.Combine(pads,"DualSenseEdge.jpg");
        File.Copy(Path.Combine(area,@"..\Originales\DualShock4.jpg"),owned);
        File.WriteAllText(custom,"personal");
        string original=Plan.Hash(owned);
        plan.Run(false,false);
        Assert(!File.Exists(owned) && File.ReadAllText(custom)=="personal","solo se retira el JPEG anterior verificado");
        plan.Run(true,false);
        Assert(Plan.Hash(owned)==original && File.ReadAllText(custom)=="personal","recuperacion exacta de diagramas antiguos");
        File.Delete(owned);File.Delete(custom);Directory.Delete(pads);Directory.Delete(Path.GetDirectoryName(pads));
        Console.WriteLine(plan.Run(false,false));
        Assert(plan.Check(out dx)==0 && !File.Exists(Path.Combine(area,"BlackOps.exe")),"nombre personalizado intacto");
        string save=plan.Latest();
        Console.WriteLine(plan.Run(false,false));
        Assert(save==plan.Latest(),"segunda ejecucion sin duplicados");
        Console.WriteLine(plan.Run(true,false));
        Assert(Plan.Hash(file)==sha && !Directory.Exists(Path.Combine(area,"NexoBO1")),"restauracion exacta");
        var bink=Path.Combine(area,"binkw32.dll");
        var bak=File.ReadAllBytes(bink);
        try{
           File.WriteAllBytes(bink,new byte[512]);
           try{plan.Run(false,false);throw new Exception("No se detecto el archivo roto");}catch(InvalidDataException){}
           Assert(Plan.Hash(file)==sha,"rechazo de bink danado");
        }finally{File.WriteAllBytes(bink,bak);}
        Console.WriteLine(plan.Run(false,false));
        Assert(plan.Check(out dx)==0 && File.ReadAllText(Path.Combine(area,@"players\prueba.dat"))=="Nexo","partidas intactas");
        }
        Application.EnableVisualStyles();
        using(var view=new Ventana()){
            view.CreateControl();
            var box=(ComboBox)typeof(Ventana).GetField("choice",BindingFlags.NonPublic|BindingFlags.Instance).GetValue(view);
            view.Opacity=0;view.ShowInTaskbar=false;view.Show();
            for(int i=0;i<80;i++){Application.DoEvents();System.Threading.Thread.Sleep(15);}
            using(var bmp=new Bitmap(view.Width,view.Height)){
                view.DrawToBitmap(bmp,new Rectangle(0,0,view.Width,view.Height));bmp.Save(Path.Combine(area,"instalador.png"));
            }
        }
    }
}
}
