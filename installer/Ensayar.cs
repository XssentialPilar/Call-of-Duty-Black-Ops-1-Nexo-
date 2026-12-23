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
    [STAThread] static int Main(){
        Console.OutputEncoding=System.Text.Encoding.UTF8;try{RunTests();return 0;}catch(Exception e){Console.Error.WriteLine(e);return 1;}
    }
    static void RunTests(){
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
        // A Steam fixture uses the test PE as a stand-in. Never run either test copy.
        var game=Path.Combine(vdf,@"common\BlackOps");
        Directory.CreateDirectory(game);
        foreach(var folder in new[]{"main","zone"}){
            foreach(var entry in Directory.GetFiles(Path.Combine(area,folder),"*",SearchOption.AllDirectories)){
                var target=Path.Combine(game,entry.Substring(area.Length+1));
                Directory.CreateDirectory(Path.GetDirectoryName(target));
                File.Copy(entry,target,true);
            }
        }
        foreach(var name in new[]{"localization.txt","binkw32.dll"})
            File.Copy(Path.Combine(area,name),Path.Combine(game,name),true);
        var sp=Path.Combine(game,"BlackOps.exe");
        var mp=Path.Combine(game,"BlackOpsMP.exe");
        var host=Path.Combine(game,"NexoBO1.exe");
        File.Copy(Assembly.GetExecutingAssembly().Location,sp,true);
        File.Copy(sp,mp,true);
        string before=Plan.Hash(sp);
        var steam=new Plan(sp,x=>{});
        bool need;
        Assert(steam.Steam && Disco.Igual(steam.Launcher,host),"Steam library");
        File.Copy(sp,host,true);
        bool conflict=false;
        try{steam.Check(out need);}catch(IOException){conflict=true;}
        Assert(conflict && Plan.Hash(host)==before,"Steam launcher name conflict");
        File.Delete(host);
        steam.Run(false,false);
        Assert(Plan.Hash(sp)==before && Plan.Hash(mp)==before && Disco.OurHost(host) &&
               !Disco.Candidato(host,true) && steam.Check(out need)==0,"Steam originals and separate launcher");
        File.Copy(host,sp,true);
        bool migrated=false;
        try{steam.Check(out need);}catch(InvalidDataException){migrated=true;}
        Assert(migrated,"Steam replaced original is detected");
        File.Copy(mp,sp,true);
        steam.Run(true,false);
        Assert(Plan.Hash(sp)==before && Plan.Hash(mp)==before && !File.Exists(host) &&
               !Directory.Exists(Path.Combine(game,"NexoBO1")),"Steam rollback");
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
           try{plan.Run(false,false);throw new Exception("No se detecto el archivo roto");}
           catch(InvalidDataException err){
               Assert(Msg.Reason(err).ToString()==new Msg("Not32","binkw32.dll").ToString(),"localized Bink error");
           }
           Assert(Plan.Hash(file)==sha,"rechazo de bink danado");
        }finally{File.WriteAllBytes(bink,bak);}
        Console.WriteLine(plan.Run(false,false));
        Assert(plan.Check(out dx)==0 && File.ReadAllText(Path.Combine(area,@"players\prueba.dat"))=="Nexo","partidas intactas");
        }
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Ventana.CheckLanguages(area,detect.First(p=>p.EndsWith(@"\Call of Duty - Black Ops\BlackOps.exe")));
    }
}

internal sealed partial class Ventana {
    static void Require(bool ok,string text){if(!ok)throw new Exception(text);}
    static void SaveFrame(Form view,string path){
        Application.DoEvents();
        foreach(Control item in view.Controls){
            if(item is Button || item is Label){
                var size=TextRenderer.MeasureText(item.Text,item.Font);
                Require(size.Width<=item.Width&&size.Height<=item.Height,
                    path+" overflow: "+item.Text+" "+size+" in "+item.Size);
            }
            if(item is TextBox && ((TextBox)item).ReadOnly)
                Require(((TextBox)item).ScrollBars==ScrollBars.None,path+" overflow: "+item.Text);
        }
        // Capture the client area only. Windows draws its own non-client frame.
        using(var bmp=new Bitmap(view.Width,view.Height)){
            view.DrawToBitmap(bmp,new Rectangle(Point.Empty,view.Size));
            var bounds=new Rectangle(view.PointToScreen(Point.Empty)-new Size(view.Location),view.ClientSize);
            using(var inner=bmp.Clone(bounds,bmp.PixelFormat))inner.Save(path,System.Drawing.Imaging.ImageFormat.Png);
        }
    }
    internal static void CheckLanguages(string area,string game){
        Console.WriteLine("Windows UI: "+System.Globalization.CultureInfo.CurrentUICulture.Name+" -> "+Languages.Code);
        foreach(string code in Languages.Codes)Require(Languages.Resolve(code)==code,"locale "+code);
        Require(Languages.Resolve("es-DO")=="es" && Languages.Resolve("fr-CA")=="fr" &&
            Languages.Resolve("pt-PT")=="pt-BR" && Languages.Resolve("zh-Hant-TW")=="zh-CN" &&
            Languages.Resolve("ja-JP")=="ja" && Languages.Resolve("ar-EG")=="en" &&
            Languages.Resolve(null)=="en","regional and fallback");
        var path=Path.Combine(area,"screens");Directory.CreateDirectory(path);
        using(var view=new Ventana()){
            view.Opacity=0;view.ShowInTaskbar=false;view.Show();Application.DoEvents();
            for(int i=0;i<1000&&view.busy;i++){Application.DoEvents();System.Threading.Thread.Sleep(10);}
            Require(!view.busy&&view.choice.Items.Contains(game),"detection");
            if(view.choice.SelectedItem as string!=game)view.choice.SelectedItem=game;
            for(int i=0;i<1000&&view.busy;i++){Application.DoEvents();System.Threading.Thread.Sleep(10);}
            Require(!view.busy&&view.target.Exe==game,"preflight");
            var initial=view.language.SelectedIndex;
            Require(Languages.Codes[initial]==Languages.WindowsLanguage(),"startup");
            bool canInstall=view.install.Enabled;
            var failure=Msg.Reason(Msg.IO("Rollback",Msg.Reason(Msg.Invalid("Corrupt","{test}")),@"C:\Test",new Msg("Space")));
            for(int i=0;i<Languages.Codes.Length;i++){
                string code=Languages.Codes[i];
                view.language.SelectedIndex=i;
                Require(Languages.Code==code&&view.Text==Languages.T("Title")&&view.install.Enabled==canInstall&&
                    view.choice.SelectedItem.ToString()==game,"switch "+code);
                SaveFrame(view,Path.Combine(path,code+".png"));
                using(var turn=new TurnSettings{Opacity=0}){
                    turn.Show();SaveFrame(turn,Path.Combine(path,code+"-turn.png"));
                    turn.CheckFields();
                }
                using(var confirm=new Confirmation(game,false,true){Opacity=0}){
                    confirm.Show();SaveFrame(confirm,Path.Combine(path,code+"-install.png"));
                    Require(confirm.ActiveControl==confirm.CancelButton,"safe default");
                }
                using(var confirm=new Confirmation(Path.Combine(area,@"steamapps\common\BlackOps\NexoBO1.exe"),false,true,true){Opacity=0}){
                    confirm.Show();SaveFrame(confirm,Path.Combine(path,code+"-steam.png"));
                    Require(confirm.ActiveControl==confirm.CancelButton,"Steam safe default");
                }
                using(var confirm=new Confirmation(game,true,false){Opacity=0}){
                    confirm.Show();SaveFrame(confirm,Path.Combine(path,code+"-restore.png"));
                }
                using(var choose=new GamePicker(null){Opacity=0}){
                    choose.Show();SaveFrame(choose,Path.Combine(path,code+"-picker.png"));
                    choose.Visit(Path.GetDirectoryName(game));
                    choose.Visit("localization.txt");
                    Require(choose.FileName==null,"reject non-executable");
                    choose.Visit(Path.GetFileName(game));
                    Require(choose.FileName==game,"manual selection");
                }
                foreach(var key in new[]{"Stop","Repair","Install","Verified","Restore","Close","Scan","Browse"}){
                    Button button=(key=="Browse"||key=="Scan"||key=="Stop")?view.find:view.install;
                    Require(TextRenderer.MeasureText(T(key),button.Font).Width<button.Width-8,code+" "+key);
                }
                var saved=view.current;
                view.searching=true;view.Lock(true);view.current=failure;
                view.language.SelectedIndex=(i+1)%Languages.Codes.Length;
                Require(view.status.Text==failure.ToString()&&view.status.Text.Contains("{test}")&&
                    view.status.Text.Contains(Languages.T("Space"))&&view.find.Text==Languages.T("Stop")&&
                    !view.install.Enabled,"progress and errors");
                view.searching=false;view.Lock(false);view.install.Enabled=canInstall;
                view.current=saved;view.language.SelectedIndex=i;view.Render();
                Console.WriteLine("OK "+code+" controls, confirmations, picker and live switch");
            }
            view.language.SelectedIndex=initial;
        }
    }
}
}
