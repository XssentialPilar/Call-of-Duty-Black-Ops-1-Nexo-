// Compile as a standalone x86 .NET Framework 4 console test. Supply a local
// NEXO setup file built from this source. Never run setup or select a file.
// Only the STA of this test is enumerated. Never use FindWindow, global input,
// keyboard shortcuts or messages to other processes.
using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;
internal static class PickerTest {
    delegate bool Visit(IntPtr hwnd,IntPtr data);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool EnumThreadWindows(uint thread,Visit visit,IntPtr data);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr hwnd,StringBuilder name,int count);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd,uint msg,IntPtr w,IntPtr l);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hwnd);
    [STAThread] static int Main(string[] args){
        if(args.Length!=1 || !File.Exists(args[0]))return 2;
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        var setup=Assembly.LoadFrom(Path.GetFullPath(args[0]));
        var method=setup.GetType("Nexo.GamePicker",true).GetMethod("Show",BindingFlags.Static|BindingFlags.NonPublic);
        var thread=GetCurrentThreadId();
        var dir=Environment.CurrentDirectory;
        foreach(bool modern in new[]{true,false}){
            bool cancelled=false;
            using(var timer=new Timer{Interval=25}){
                timer.Tick+=(s,e)=>{
                    EnumThreadWindows(thread,(hwnd,unused)=>{
                        var title=new StringBuilder(100);
                        GetClassName(hwnd,title,title.Capacity);
                        if(title.ToString()!="#32770" || !IsWindowVisible(hwnd))return true;
                        cancelled=PostMessage(hwnd,0x0010,IntPtr.Zero,IntPtr.Zero);
                        if(cancelled)timer.Stop();
                        return false;
                    },IntPtr.Zero);
                };
                timer.Start();
                var result=method.Invoke(null,new object[]{null,Path.GetFullPath(args[0]),modern});
                if(!cancelled || result!=null || Environment.CurrentDirectory!=dir)return 3;
            }
            Console.WriteLine("PASS native OpenFileDialog, AutoUpgradeEnabled={0}, cancel and original directory",modern);
        }
        return 0;
    }
}
