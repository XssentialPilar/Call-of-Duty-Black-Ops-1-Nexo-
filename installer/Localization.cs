using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;

namespace Nexo {
internal static class Languages {
    // This order also determines keyboard navigation in the picker.
    internal static readonly string[] Codes = {
        "de", "en", "es-419", "fr", "it", "nl", "pl", "pt-BR", "tr", "ru", "uk", "ja", "ko", "zh-CN"
    };
    [DllImport("kernel32.dll")]
    static extern ushort GetUserDefaultUILanguage();

    static readonly Dictionary<string,Dictionary<string,string>> Tables = Load();
    internal static volatile string Code = WindowsLanguage();

    static Dictionary<string,Dictionary<string,string>> Load(){
        var tables = new Dictionary<string,Dictionary<string,string>>();
        foreach(string code in Codes){
            var entries = new Dictionary<string,string>();
            using(var stream = typeof(Languages).Assembly.GetManifestResourceStream("locale."+code))
            using(var reader = new StreamReader(stream,System.Text.Encoding.UTF8)){
                string row;
                while((row=reader.ReadLine())!=null){
                    int split=row.IndexOf('=');
                    entries.Add(row.Substring(0,split),row.Substring(split+1));
                }
            }
            tables.Add(code,entries);
        }
        return tables;
    }

    internal static string WindowsLanguage(){
        try{return Resolve(CultureInfo.GetCultureInfo(GetUserDefaultUILanguage()).Name);}
        catch(CultureNotFoundException){return Resolve(CultureInfo.CurrentUICulture.Name);}
    }
    internal static string Resolve(string name){
        string[] parts=(name??"").Split('-');
        string language=parts[0];
        foreach(string code in Codes)
            if(String.Equals(code.Split('-')[0],language,StringComparison.OrdinalIgnoreCase))return code;
        return "en";
    }
    internal static string Native(string code){return Tables[code]["Native"];}
    internal static string T(string key){return Tables[Code][key];}
}

// Keep parameters separate until display time. A locale change also updates
// in-flight progress, completion notices and the causes of nested failures.
[Serializable]
internal sealed class Msg {
    readonly string key;
    readonly object[] args;
    internal Msg(string key,params object[] args){this.key=key;this.args=args;}
    public override string ToString(){
        return string.Format(CultureInfo.CurrentCulture,Languages.T(key),args);
    }
    static Exception Mark(Exception e, Msg m){e.Data["Nexo.Message"]=m;return e;}
    internal static Exception IO(string key,params object[] args){
        var m=new Msg(key,args);return Mark(new IOException(m.ToString()),m);
    }
    internal static Exception Invalid(string key,params object[] args){
        var m=new Msg(key,args);return Mark(new InvalidDataException(m.ToString()),m);
    }
    internal static Exception Unsupported(string key){
        var m=new Msg(key);return Mark(new NotSupportedException(m.ToString()),m);
    }
    internal static Msg Reason(Exception e){
        var m=e.Data["Nexo.Message"] as Msg;
        if(m!=null)return m;
        if(e is UnauthorizedAccessException || e is System.Security.SecurityException)return new Msg("Denied");
        int hr=Marshal.GetHRForException(e);
        if(hr==unchecked((int)0x80070020)||hr==unchecked((int)0x80070021))return new Msg("FileBusy");
        if(hr==unchecked((int)0x80070070))return new Msg("Space");
        return new Msg("SystemError","0x"+hr.ToString("X8"));
    }
}
}
