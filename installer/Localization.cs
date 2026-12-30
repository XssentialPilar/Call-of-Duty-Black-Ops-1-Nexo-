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

    static string WindowsTag(){
        try{return CultureInfo.GetCultureInfo(GetUserDefaultUILanguage()).Name;}
        catch(CultureNotFoundException){return CultureInfo.CurrentUICulture.Name;}
    }
    internal static string WindowsLanguage(){return Resolve(WindowsTag());}
    internal static string WindowsPack(){return PackFor(WindowsTag(),CultureInfo.CurrentCulture.Name);}
    // The installer window can fall back to a related translation. An
    // optional game pack should be preselected only for a matching region.
    internal static string PackFor(string name,string regional){
        string tag=(name??"").Replace('_','-').ToLowerInvariant();
        string hint=(regional??"").Replace('_','-').ToLowerInvariant();
        if(tag.Length==2 && hint.StartsWith(tag+"-",StringComparison.Ordinal))tag=hint;
        string[] parts=tag.Split('-');
        string script=parts.Length>1 && parts[1].Length==4?parts[1]:"";
        int index=script==""?1:2;
        string region=parts.Length>index?parts[index]:"";
        if(parts[0]=="es"){
            const string latin="|419|mx|us|ar|bo|cl|co|cr|cu|do|ec|gt|hn|ni|pa|pe|pr|py|sv|uy|ve|";
            return (region.Length==2 || region=="419") && latin.Contains("|"+region+"|")?"es-419":null;
        }
        if(parts[0]=="pt")return region=="br"?"pt-BR":null;
        if(parts[0]=="zh")return script=="hans" || (script=="" && (region=="cn" || region=="sg"))?"zh-CN":null;
        return Resolve(tag);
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
