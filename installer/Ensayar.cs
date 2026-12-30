using System;
using System.Linq;
using System.IO;
using System.Reflection;
using System.Collections.Generic;
using System.Windows.Forms;
using System.Drawing;
using System.Runtime.InteropServices;
namespace Nexo{
internal class Ensayar {
    static void Assert(bool ok,string reason){if(!ok)throw new Exception(reason);Console.WriteLine("OK "+reason);}
    [STAThread] static int Main(string[] args){
        Console.OutputEncoding=System.Text.Encoding.UTF8;
        try{
            Disco.RestrictDllSearch();
            if(args.Length==1 && args[0]=="--verify-package"){
                VerifyPackage();
                return 0;
            }
            if(args.Length==1 && args[0]=="--verify-retail"){
                VerifyRetail();
                return 0;
            }
            if(args.Length!=0)throw new ArgumentException("Expected an installer QA option or no arguments");
            RunTests();return 0;
        }catch(Exception e){Console.Error.WriteLine(e);return 1;}
    }
    static bool Rejects(Action test){
        try{test();return false;}
        catch(InvalidDataException){return true;}
        catch(IOException){return true;}
    }
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    delegate bool GetPolicy(IntPtr process,int policy,out uint bits,uint size);
    static void CheckImagePolicies(){
        var address=Disco.KernelAddress("GetProcessMitigationPolicy");
        if(address==IntPtr.Zero)return;
        var read=(GetPolicy)Marshal.GetDelegateForFunctionPointer(address,typeof(GetPolicy));
        uint flags;
        IntPtr current=new IntPtr(-1);
        if(read(current,6,out flags,sizeof(uint)))Assert((flags&1)!=0,"extension points disabled");
        if(read(current,10,out flags,sizeof(uint)))Assert((flags&3)==3,"no remote or low integrity image loads");
    }
    // Fully isolated. Do not scan for BO1, open a game, or invoke DXSETUP.
    static void VerifyPackage(){
        CheckImagePolicies();
        Assert(Languages.Resolve("es-ES")=="es-419" && Languages.PackFor("es-ES","es-MX")==null &&
               Languages.PackFor("es-ES_tradnl","es-419")==null && Languages.PackFor("es-GQ","es-MX")==null &&
               Languages.PackFor("es-MX","es-ES")=="es-419" && Languages.PackFor("ES_ar","en-US")=="es-419" &&
               Languages.PackFor("es","es-419")=="es-419" && Languages.PackFor("es","en-US")==null &&
               Languages.PackFor("pt-PT","pt-BR")==null && Languages.PackFor("pt-BR","pt-PT")=="pt-BR" &&
               Languages.PackFor("zh-Hant-TW","zh-CN")==null && Languages.PackFor("zh-Hans-SG","zh-TW")=="zh-CN" &&
               Languages.PackFor("fr-CA","es-419")=="fr","regional pack suggestions independent of window language");
        Plan.CheckPackage();
        Console.WriteLine("OK hashes and lengths of "+(Contents.Game.Length+Contents.Ucrt.Length+Contents.Dx.Length)+" resources");
        foreach(var path in new[]{@"..\BlackOps.exe",@"C:BlackOps.exe",@"\\server\share\BlackOps.exe",@"C:\game\BlackOps.exe:extra.exe"})
            if(!Rejects(()=>Disco.LocalPath(path)))throw new Exception("Bad target accepted");
        foreach(var path in new[]{@"NexoBO1\..\file.dll",@"NexoBO1\private:other",@"NexoBO1\NUL.dll",@"C:\other.dll",@"NexoBO1\\other.dll",@"NexoBO1\bad.\x"})
            if(!Rejects(()=>new Pieza(path,"","",1).ValidateName(false)))throw new Exception("Bad package path accepted");
        Assert(Rejects(()=>new Pieza(@"sub\DXSETUP.exe","","",1).ValidateName(true)),"path containment");
        var f=Contents.Game.Where(x=>x.Name.EndsWith(".dll",StringComparison.OrdinalIgnoreCase)).OrderBy(x=>x.Length).First();
        Assert(Rejects(()=>new Pieza(f.Name,"not.present",f.Sha,f.Length).Unpack(Stream.Null)) &&
               Rejects(()=>new Pieza(f.Name,f.Resource,"-",f.Length).Unpack(Stream.Null)) &&
               Rejects(()=>new Pieza(f.Name,f.Resource,f.Sha,f.Length-1).Unpack(Stream.Null)) &&
               Rejects(()=>new Pieza(f.Name,f.Resource,f.Sha,f.Length+1).Unpack(Stream.Null)),"missing, corrupt or incorrectly sized resource");
        string dir=Path.Combine(Path.GetTempPath(),"Nexo-Integrity-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        string pathTemp=Path.Combine(dir,"fixture.bin");
        try{
            using(Plan.PinPath(dir,true)){
                bool refused=false;
                try{Directory.Move(dir,dir+"-moved");}
                catch(IOException){refused=true;}
                catch(UnauthorizedAccessException){refused=true;}
                if(!refused)Directory.Move(dir+"-moved",dir);
                Assert(refused,"temporary DLL directory is pinned");
                f.Extraer(pathTemp);
                Assert(Rejects(()=>Plan.PinPath(pathTemp,true).Dispose()),"a file cannot substitute for a directory");
            }
            using(Plan.PinVerified(pathTemp,f)){
                Assert(Plan.Hash(pathTemp)==f.Sha && Rejects(()=>File.OpenWrite(pathTemp).Dispose()),"verified read-only dependency");
            }
            using(var file=File.Open(pathTemp,FileMode.Open,FileAccess.ReadWrite)){
                int b=file.ReadByte();file.Position=0;file.WriteByte((byte)(b^1));
            }
            Assert(Rejects(()=>Plan.PinVerified(pathTemp,f).Dispose()),"changed dependency rejected");
            Assert(Rejects(()=>Disco.PE(pathTemp,true)),"invalid DLL header rejected");
        }finally{File.Delete(pathTemp);Directory.Delete(dir);}
        Disco.PE(Assembly.GetExecutingAssembly().Location,false);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        using(var v=new Ventana(false))
        using(var d=GamePicker.Create(null,true))
            Assert(v.Controls.Count>0 && d.RestoreDirectory,"WinForms initialization and native picker");
    }
    static void VerifyRetail(){
        // Strictly isolated from every game path. The folder and its marker
        // are created by tools/qa/validate_setup_languages.py for this test.
        string root=Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,@"..\Retail Test"));
        if(File.ReadAllText(Path.Combine(root,"entorno.test"))!="synthetic-v1" ||
           Directory.Exists(Path.Combine(root,"NexoBO1")))throw new Exception("Wrong fixture");
        string file=Path.Combine(root,"Mi Black Ops.exe");
        string sha=Plan.Hash(file);
        const uint all=1u|2u|8u|32u|64u|256u|512u|2048u;
        // French is subtitle-only. Germany is missing a chapter and has
        // a correct UI. All the other six languages have both tracks.
        const uint valid=(all&~2u)|((all&~8u)<<16);
        uint actual=Plan.DetectRetail(root);
        Assert(actual==valid,"original PC tracks "+actual);
        string episode=Path.Combine(root,@"zone\italian\it_pentagon.ff");
        string savedEpisode=Path.Combine(root,"clean-episode.ff");
        string mixedEpisode=Path.Combine(root,"mixed-episode.ff");
        File.Move(episode,savedEpisode);
        try{
            File.Copy(mixedEpisode,episode);
            Assert(Plan.DetectRetail(root)==(valid&~(32u<<16)),"foreign chapter hidden without losing the UI");
        }finally{
            if(File.Exists(episode))File.Move(episode,Path.Combine(root,"checked-episode.ff"));
            File.Move(savedEpisode,episode);
        }
        Assert(Plan.DetectRetail(root)==valid,"restored original Italian chapter");
        Assert(Plan.Overlap(@"NexoBO1\Languages\es-419\localizedstrings\menu.str")==0 &&
               Plan.Overlap(@"NexoBO1\Languages\es-419\subtitles\cuba.str")==0 &&
               Plan.Overlap(@"NexoBO1\Languages\es-ES\localizedstrings\menu.str")==64 &&
               Plan.Overlap(@"NexoBO1\Languages\fr-FR\extensions\menu.str")==0 &&
               Plan.Overlap(@"NexoBO1\Languages\ru-RU\localizedstrings\menu.str")==256 &&
               Plan.Overlap(@"NexoBO1\Languages\ja-JP\subtitles\cuba.str")==1u<<27,"track ids");
        bool dx;
        Plan plan=new Plan(file,x=>{});
        int expected=Contents.Game.Count(f=>(Plan.Overlap(f.Name)&valid)==0);
        Assert(plan.Check(out dx)==expected && !dx && expected<Contents.Game.Length,"selective plan size");
        string original=Path.Combine(root,@"zone\spanish\sp_code_post_gfx.ff");
        string before=Plan.Hash(original);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        using(var selector=new PackSelector(plan,Packs.All)){
            Assert(selector.Mask==plan.Available && selector.Mask!=Packs.All,"no duplicate native packs");
            selector.SetAll(false);
            Assert(selector.Mask==0,"clear available languages");
            selector.SetAll(true);
            Assert(selector.Mask==plan.Available,"native languages stay disabled");
        }
        uint latin=Packs.Bit(Array.IndexOf(Packs.Tags,"es-419"));
        Assert(plan.Suggested("es-419")==latin && plan.Suggested("it")==0 &&
               plan.Suggested("en")==0,"suggest only missing languages");
        plan.Selection=0;
        int core=plan.Check(out dx);
        Assert(core<expected && core>0,"core only");
        plan.Run(false,false);
        string languageRoot=Path.Combine(root,Packs.Prefix);
        Assert(plan.Check(out dx)==0 && plan.Present==0 &&
               File.Exists(Path.Combine(languageRoot,@"it-IT\extensions\nexo.str")) &&
               !Directory.Exists(Path.Combine(languageRoot,"es-419")),"base with native extensions");
        plan.Selection=latin;
        Assert(plan.Check(out dx)>0,"language-only update");
        plan.Run(false,false);
        Assert(plan.Check(out dx)==0 && plan.Complete==latin &&
               File.Exists(Path.Combine(languageRoot,@"es-419\extensions\nexo.str")),"only Latin American Spanish");
        plan.Selection=0;
        Assert(plan.Check(out dx)==0 && plan.Suggested("en")==latin &&
               plan.Suggested(Languages.PackFor("es-ES","es-419"))==latin,"unchecking preserves existing files");
        plan.Run(true,false);
        Assert(plan.Check(out dx)==0 && plan.Present==0 && Plan.Hash(original)==before,"undo optional language only");
        plan.Run(true,false);
        Assert(sha==Plan.Hash(file) && !Directory.Exists(languageRoot),"undo core");
        plan.Selection=Packs.All;
        Assert(plan.Check(out dx)==expected,"reinstall all packs");
        plan.Run(false,false);
        Assert(plan.Check(out dx)==0,"nothing to repair after omission");
        foreach(var f in Contents.Game){
            string dest=f.Name=="BlackOps.exe"?file:Path.Combine(root,f.Name);
            bool skip=(valid&Plan.Overlap(f.Name))!=0;
            if(skip ? File.Exists(dest) : Plan.Hash(dest)!=f.Sha)
                throw new Exception("Selective extraction "+f.Name);
        }
        foreach(string tag in new[]{"fr-FR","de-DE","pl-PL","ru-RU","ja-JP","it-IT","es-419","en-US"})
            Assert(File.Exists(Path.Combine(root,@"NexoBO1\Languages",tag,@"extensions\nexo.str")),"extension "+tag);
        string fr=Path.Combine(root,@"NexoBO1\Languages\fr-FR");
        string de=Path.Combine(root,@"NexoBO1\Languages\de-DE");
        Assert(Directory.Exists(Path.Combine(fr,"localizedstrings")) &&
               !Directory.Exists(Path.Combine(fr,"subtitles")) &&
               !Directory.Exists(Path.Combine(de,"localizedstrings")),"missing tracks only");
        bool germanCaptions=Contents.Game.Any(f=>f.Name.Contains(@"\de-DE\subtitles\"));
        Assert(Directory.Exists(Path.Combine(de,"subtitles"))==germanCaptions,
               "German UI is independent of subtitles");
        Assert(Directory.Exists(Path.Combine(root,@"NexoBO1\Languages\es-419\subtitles"))==
               Contents.Game.Any(f=>f.Name.Contains(@"\es-419\subtitles\")),"No Castilian substitution");
        Console.WriteLine("PASS retail mix: {0} bundled files, {1} omitted, {2} required",
                          Contents.Game.Length,Contents.Game.Length-expected,expected);
        Assert(!Directory.Exists(Path.Combine(root,@"NexoBO1\Languages\es-ES")) &&
               Directory.Exists(Path.Combine(root,@"NexoBO1\Languages\es-419\localizedstrings")) &&
               Plan.Hash(original)==before,"es-419 coexists with original Spanish");
        string it=Path.Combine(root,@"zone\italian");
        string other=Path.Combine(root,"temporarily-removed");
        Directory.Move(it,other);
        try{
            Assert(plan.Check(out dx)>0,"missing retail track offers repair");
            new Plan(file,x=>{}).Run(true,false);
            Assert(sha==Plan.Hash(file) && !Directory.Exists(Path.Combine(root,"NexoBO1")) &&
                   Plan.Hash(original)==before,"restore survives a changed inventory");
        }finally{Directory.Move(other,it);}
    }
    static void RunTests(){
        string area=Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,@"..\Control Final"));
        if(!File.Exists(Path.Combine(area,"entorno.test")))throw new Exception("Ensayo");
        foreach(string value in new[]{"5.1.2600","5.2.3790","6.0.6002","6.1.7600"})
            Assert(!Disco.EngineSupported(PlatformID.Win32NT,new Version(value),
                n=>{throw new Exception("premature loader probe");}),value);
        foreach(string value in new[]{"6.1.7601","6.2.9200","6.3.9600","10.0.19045","10.0.22631"}){
            var system=new Version(value);
            Assert(Disco.EngineSupported(PlatformID.Win32NT,system,n=>true),value);
            foreach(string missing in new[]{"LoadLibraryExW","AddDllDirectory","SetDefaultDllDirectories"})
                Assert(!Disco.EngineSupported(PlatformID.Win32NT,system,n=>n!=missing),value+" "+missing);
        }
        Assert(!Disco.EngineSupported(PlatformID.Win32NT,new Version(10,0,19045),
                n=>{throw new DllNotFoundException();}),"loader not present");
        Assert(!Disco.EngineSupported(PlatformID.Win32NT,new Version(10,0,19045),
                n=>{throw new EntryPointNotFoundException();}),"missing loader symbol");
        Console.WriteLine("OK simulated OS and loader checks XP to Windows 11");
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
        string locale=Path.Combine(area,"localization.txt");
        byte[] localeBackup=File.ReadAllBytes(locale);
        File.WriteAllText(locale,"english\r\nWIN_TEST\r\n\"Before\"\r\n");
        plan.Run(false,false);
        Assert(!File.Exists(owned) && File.ReadAllText(custom)=="personal","solo se retira el JPEG anterior verificado");
        File.WriteAllText(locale,"spanish-419\r\n// [NEXO.Languages]\r\n// Voices=english\r\n// GameText=spanish-419\r\n// Subtitles=english\r\n// [/NEXO.Languages]\r\nWIN_TEST\r\n\"After\"\r\n");
        plan.Run(true,false);
        Assert(File.ReadAllText(locale)=="english\r\nWIN_TEST\r\n\"After\"\r\n","restaurar solo la cabecera nativa");
        File.WriteAllBytes(locale,localeBackup);
        Assert(Plan.Hash(owned)==original && File.ReadAllText(custom)=="personal","recuperacion exacta de diagramas antiguos");
        File.Delete(owned);File.Delete(custom);Directory.Delete(pads);Directory.Delete(Path.GetDirectoryName(pads));
        Console.WriteLine(plan.Run(false,false));
        Assert(plan.Check(out dx)==0 && !File.Exists(Path.Combine(area,"BlackOps.exe")),"nombre personalizado intacto");
        string save=plan.Latest();
        Console.WriteLine(plan.Run(false,false));
        Assert(save==plan.Latest(),"segunda ejecucion sin duplicados");
        Console.WriteLine(plan.Run(true,false));
        Assert(Plan.Hash(file)==sha && !Directory.Exists(Path.Combine(area,"NexoBO1")),"restauracion exacta");
        AudioTests.Run();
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
    // Project the unshown form's logical grid through the same edge rounding
    // and font sizes as PanelForm. Never change Windows DPI or resize the
    // active installer. SaveFrame separately checks real, laid-out controls.
    static void CheckGrid(Ventana v,string code,float scale){
        v.UiScale=scale;
        var client=new Rectangle(0,0,v.Px(v.ClientSize.Width),v.Px(v.ClientSize.Height));
        var actions=new List<Rectangle>();
        string test=code+" "+scale.ToString("P0")+" ";
        foreach(Control c in v.Controls){
            Rectangle r=Rectangle.FromLTRB(v.Px(c.Left),v.Px(c.Top),v.Px(c.Right),v.Px(c.Bottom));
            Require(r.Width>0&&r.Height>0&&client.Contains(r),test+"outside client "+c.GetType().Name);
            if(c is Button || c is ComboBox || c is TextBox){
                Require(!actions.Any(other=>other.IntersectsWith(r)),test+"overlap "+c.GetType().Name);
                actions.Add(r);
            }
            if(!(c is Button || c is Label || c==v.language))continue;
            using(var font=new Font(c.Font.FontFamily,c.Font.Size*scale,c.Font.Style,GraphicsUnit.Pixel)){
                string text=c==v.language?Languages.Native(code):c.Text;
                int space=r.Width-(c==v.language?v.Px(28):0);
                var measured=TextRenderer.MeasureText(text,font);
                Require(measured.Width<=space&&measured.Height<=r.Height,
                    test+"text does not fit "+text+" "+measured+" in "+r.Size);
            }
        }
    }
    static void CheckVisualStates(Plan fixture){
        string saved=Languages.Code;
        try{
            // No search, writes or button clicks. CheckedFiles only consumes
            // the existing plan's metadata and synthetic preflight results.
            using(var v=new Ventana(false)){
                v.target=fixture;
                for(int i=0;i<Languages.Codes.Length;++i){
                    string code=Languages.Codes[i];
                    v.language.SelectedIndex=i;
                    v.CheckedFiles(1234,true,null);v.Render();
                    Require(!v.Verified()&&!v.Failure()&&v.install.Enabled&&v.undo.Enabled&&
                        v.install.Text==T("Repair")&&v.turn.Text==T("Turn"),code+" repair state");
                    foreach(float scale in new[]{.8f,.92f,1f,1.25f,1.5f,2f})CheckGrid(v,code,scale);
                    v.UiScale=1f;
                    v.CheckedFiles(0,false,null);v.Render();
                    Require(v.Verified()&&!v.Failure()&&!v.install.Enabled&&!v.undo.Enabled&&
                        v.install.Text==T("Verified"),code+" verified state");
                    v.Lock(true);v.Render();
                    Require(!v.Verified()&&!v.Failure()&&!v.find.Enabled&&!v.browse.Enabled&&
                        !v.choice.Enabled&&!v.turn.Enabled&&v.language.Enabled,code+" busy state");
                    v.Lock(false);
                    v.headline=new Msg("Invalid");v.Render();
                    Require(v.Failure()&&!v.Verified()&&!v.install.Enabled,code+" invalid state");
                    v.headline=new Msg("Interrupted");v.Render();
                    Require(v.Failure()&&!v.Verified()&&v.browse.Enabled&&v.find.Enabled,code+" retry state");
                    v.CheckedFiles(1,false,null);v.Render();
                    Require(!v.Failure()&&!v.Verified()&&v.install.Enabled&&!v.undo.Enabled&&
                        v.install.Text==T("Install"),code+" fresh state");
                }
            }
        }finally{Languages.Code=saved;}
        Console.WriteLine("OK installer state transitions and six projected scales in all locales");
    }
    static void SaveFrame(Form view,string path){
        Application.DoEvents();
        foreach(Control item in view.Controls){
            Require(view.ClientRectangle.Contains(item.Bounds),path+" control outside client "+item.GetType().Name);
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
        Require(Languages.Resolve("es-DO")=="es-419" && Languages.Resolve("es-MX")=="es-419" && Languages.Resolve("es-ES")=="es-419" && Languages.Resolve("es")=="es-419" && Languages.Resolve("fr-CA")=="fr" &&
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
            CheckVisualStates(view.target);
            bool canInstall=view.install.Enabled;
            var failure=Msg.Reason(Msg.IO("Rollback",Msg.Reason(Msg.Invalid("Corrupt","{test}")),@"C:\Test",new Msg("Space")));
            for(int i=0;i<Languages.Codes.Length;i++){
                string code=Languages.Codes[i];
                view.language.SelectedIndex=i;
                Require(Languages.Code==code&&view.Text==Languages.T("Title")&&view.install.Enabled==canInstall&&
                    view.choice.SelectedItem.ToString()==game,"switch "+code);
                SaveFrame(view,Path.Combine(path,code+".png"));
                using(var dialog=new PackSelector(view.target,view.target.Selection){Opacity=0}){
                    dialog.Show();SaveFrame(dialog,Path.Combine(path,code+"-packs.png"));
                    Require(dialog.Mask==view.target.Selection,"initial languages");
                    dialog.SetAll(true);Require(dialog.Mask==view.target.Available,"all languages");
                    dialog.SetAll(false);Require(dialog.Mask==0,"clear languages");
                }
                using(var turn=new TurnSettings{Opacity=0}){
                    turn.Show();SaveFrame(turn,Path.Combine(path,code+"-turn.png"));
                    turn.CheckFields();
                }
                using(var confirm=new Confirmation(game,false,true,false,13){Opacity=0}){
                    confirm.Show();SaveFrame(confirm,Path.Combine(path,code+"-install.png"));
                    Require(confirm.ActiveControl==confirm.CancelButton,"safe default");
                }
                using(var confirm=new Confirmation(Path.Combine(area,@"steamapps\common\BlackOps\NexoBO1.exe"),false,true,true){Opacity=0}){
                    confirm.Show();SaveFrame(confirm,Path.Combine(path,code+"-steam.png"));
                    Require(confirm.ActiveControl==confirm.CancelButton,"Steam safe default");
                }
                using(var confirm=new Confirmation(game,true,false){Opacity=0}){
                    confirm.Show();SaveFrame(confirm,Path.Combine(path,code+"-restore.png"));
                    Require(confirm.ActiveControl==confirm.CancelButton,"restore safe default");
                }
                foreach(bool modern in new[]{false,true}){
                    using(var choose=GamePicker.Create(game,modern)){
                        Require(choose.AutoUpgradeEnabled==modern&&choose.Title==T("Select")&&
                            choose.RestoreDirectory&&choose.CheckFileExists&&choose.CheckPathExists&&
                            choose.ValidateNames&&!choose.Multiselect&&choose.Filter.EndsWith("|*.exe")&&
                            choose.InitialDirectory==Path.GetDirectoryName(game)&&
                            Path.GetFileName(choose.FileName)==Path.GetFileName(game),code+" native picker");
                    }
                }
                Require(GamePicker.Validate(game)==game,code+" manual selection");
                foreach(string bad in new[]{Path.Combine(area,"localization.txt"),
                        Path.Combine(area,"not-installed.exe"),"relative.exe"}){
                    bool denied=false;
                    try{GamePicker.Validate(bad);}catch(Exception){denied=true;}
                    Require(denied,code+" reject non-game path");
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
                    view.progress.Visible&&view.progress.Style==ProgressBarStyle.Marquee&&view.find.Enabled&&
                    !view.install.Enabled&&!view.choice.Enabled&&!view.packs.Enabled,"progress and errors");
                view.searching=false;view.Lock(false);view.install.Enabled=canInstall;
                view.current=saved;view.language.SelectedIndex=i;view.Render();
                Require(!view.progress.Visible&&view.choice.Enabled&&view.turn.Enabled&&
                    view.choice.SelectedItem.ToString()==game&&view.install.Enabled==canInstall,code+" idle state");
                Console.WriteLine("OK "+code+" controls, confirmations, picker and live switch");
            }
            view.language.SelectedIndex=initial;
        }
    }
}
}
