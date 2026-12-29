using System;
using System.IO;
using System.Linq;
using System.Windows.Forms;
using System.Drawing;
using System.Drawing.Drawing2D;

namespace Nexo {
// This order is independent of the installer language list and the engine's
// numeric locale IDs. Only explicit tags under the private root are optional.
internal static class Packs {
    internal const string Prefix=@"NexoBO1\Languages\";
    internal static readonly string[] Tags={
        "de-DE","es-419","fr-FR","it-IT","nl-NL","pl-PL","pt-BR",
        "tr-TR","ru-RU","uk-UA","ja-JP","ko-KR","zh-CN"
    };
    internal static readonly string[] Codes={
        "de","es-419","fr","it","nl","pl","pt-BR","tr","ru","uk","ja","ko","zh-CN"
    };
    internal const uint All=(1u<<13)-1;
    internal static uint Bit(int index){return 1u<<index;}
    internal static int Count(uint mask){
        int n=0;
        while(mask!=0){mask&=mask-1;++n;}
        return n;
    }
    internal static int Index(string name){
        if(String.IsNullOrEmpty(name))throw Msg.Invalid("Corrupt",name??"");
        if(!name.StartsWith(Prefix,StringComparison.Ordinal))return -1;
        var path=name.Substring(Prefix.Length).Split('\\');
        if(path.Length!=3 || !path[2].EndsWith(".str",StringComparison.Ordinal) ||
           (path[1]!="extensions"&&path[1]!="subtitles"&&path[1]!="localizedstrings"))
            throw Msg.Invalid("Corrupt",name);
        if(path[0]=="en-US" && path[1]=="extensions")return -1;
        int index=Array.IndexOf(Tags,path[0]);
        if(index<0)throw Msg.Invalid("Corrupt",name);
        return index;
    }
    internal static string Name(int index){return Languages.Native(Codes[index]);}
}

internal partial class Plan {
    // The UI changes a bitset on the UI thread. The worker always rebuilds
    // the inventory under the install mutex before making a transaction.
    internal uint Selection=Packs.All;
    internal uint Available=Packs.All,Present,Complete,NativeUI,NativeSubs;
    internal readonly int[] Changes=new int[Packs.Tags.Length];
    internal readonly long[] Bytes=new long[Packs.Tags.Length];
    int coreChanges;
    string[] inspected;
    internal int Pending(uint selection){
        int pending=coreChanges;
        for(int j=0;j<Changes.Length;j++)
            if((selection&Packs.Bit(j))!=0)pending+=Changes[j];
        return pending;
    }
    internal uint Suggested(string code){
        int index=Array.IndexOf(Packs.Codes,code);
        return (Present|(index<0?0u:Packs.Bit(index)))&Available;
    }
    internal bool Required(Pieza part){
        return part.Option<0 || (part.Extension && (NativeUI&Packs.Bit(part.Option))!=0);
    }
    bool Omit(int i){
        var f=Files[i];
        if((retail&f.Stock)!=0)return true;
        return !Required(f) && (Selection&Packs.Bit(f.Option))==0;
    }
    int Inventory(){
        NativeUI=NativeSubs=Present=0;
        coreChanges=0;
        inspected=new string[Files.Length];
        Array.Clear(Changes,0,Changes.Length);
        Array.Clear(Bytes,0,Bytes.Length);
        for(int j=0;j<Packs.Tags.Length;j++){
            uint stock=Overlap(Packs.Prefix+Packs.Tags[j]+@"\localizedstrings\menu.str");
            if((retail&stock)!=0)NativeUI|=Packs.Bit(j);
            if((retail&(stock<<16))!=0)NativeSubs|=Packs.Bit(j);
        }
        Available=Packs.All&~(NativeUI&NativeSubs);
        for(int i=0;i<Files.Length;i++){
            var f=Files[i];
            if((retail&f.Stock)!=0){inspected[i]="*";continue;}
            string path=Target(i);
            if(Directory.Exists(path))throw Msg.IO("Folder",path);
            // Current checks the entire parent chain before opening the file.
            string actual=inspected[i]=Current(i);
            bool change=actual!=f.Sha;
            if(Required(f)){if(change)coreChanges++;continue;}
            int j=f.Option;
            if(actual!="-")Present|=Packs.Bit(j);
            if(change){Changes[j]++;Bytes[j]+=f.Length;}
        }
        Complete=Present;
        for(int j=0;j<Changes.Length;j++)if(Changes[j]!=0)Complete&=~Packs.Bit(j);
        return Pending(Selection);
    }
}

// Use actual Windows checkboxes so Space, Tab, screen readers and high
// contrast retain their native semantics. The second column describes
// the effective track, not the installer language.
internal sealed class PackSelector : PanelForm {
    readonly Plan plan;
    readonly CheckBox[] rows=new CheckBox[Packs.Tags.Length];
    readonly Label count;
    readonly Button apply;
    readonly ToolTip hint=new ToolTip();
    internal uint Mask {
        get{
            uint answer=0;
            for(int j=0;j<rows.Length;j++)
                if(rows[j].Checked && rows[j].Enabled)answer|=Packs.Bit(j);
            return answer;
        }
    }
    internal static string SizeText(long bytes){
        return (bytes/1048576.0).ToString("0.0")+" MB";
    }
    string State(int j){
        uint bit=Packs.Bit(j);
        if((plan.Available&bit)==0)return T("PacksNative");
        if((plan.Complete&bit)!=0)return T("PacksAdded");
        if((plan.NativeUI&bit)!=0)return T("PacksMenu")+" · "+T("PacksNative");
        if((plan.NativeSubs&bit)!=0)return T("PacksSub")+" · "+T("PacksNative");
        if((plan.Present&bit)!=0)return T("PacksPartial");
        return SizeText(plan.Bytes[j]);
    }
    internal PackSelector(Plan target,uint selection):base(844,620){
        plan=target;
        Text=T("Packs");
        Caption(T("Packs"),30,17,765,32,23,Paper,true).TextAlign=ContentAlignment.MiddleLeft;
        var help=Readout(32,54,778,43);
        Display(help,T("PacksHelp"));help.TabStop=false;
        ButtonAt("PacksAll",32,103,204,(s,e)=>SetAll(true));
        ButtonAt("PacksNone",246,103,208,(s,e)=>SetAll(false));
        count=Caption("",458,104,352,38,15,Amber,true);
        count.TextAlign=ContentAlignment.MiddleRight;
        for(int j=0;j<rows.Length;j++){
            int x=32+(j%2)*396,y=160+(j/2)*45;
            bool available=(plan.Available&Packs.Bit(j))!=0;
            var row=new CheckBox{Text="   "+Packs.Name(j),UseMnemonic=false,
                AutoSize=false,Font=Face(15,true),Enabled=available,
                Checked=available && (selection&Packs.Bit(j))!=0,
                AccessibleName=Packs.Name(j),AccessibleDescription=State(j)};
            row.SetBounds(x+12,y+2,181,36);
            row.Cursor=available?Cursors.Hand:Cursors.Default;
            rows[j]=row;Controls.Add(row);
            var tag=Caption(State(j),x+197,y+3,173,34,13,Muted);
            tag.TextAlign=ContentAlignment.MiddleRight;
            if(!SystemInformation.HighContrast){
                tag.BackColor=row.BackColor=Surface;
                if(!available || (plan.Complete&Packs.Bit(j))!=0)tag.ForeColor=Color.FromArgb(136,220,184);
            }
            hint.SetToolTip(row,Packs.Tags[j]+"   /   "+State(j));
            row.CheckedChanged+=(s,e)=>RefreshCount();
            if(available){
                tag.Cursor=Cursors.Hand;
                tag.Click+=(s,e)=>{row.Focus();row.Checked=!row.Checked;};
            }
        }
        Caption(T("PacksBase"),440,431,360,39,14,Muted,true).TextAlign=ContentAlignment.MiddleCenter;
        var note=Readout(32,485,780,54);note.TabStop=false;
        Display(note,T("PacksNote"));
        if(!SystemInformation.HighContrast)note.ForeColor=Muted;
        CancelButton=ButtonAt("Cancel",375,557,185,(s,e)=>DialogResult=DialogResult.Cancel);
        apply=ButtonAt("PacksApply",572,557,240,(s,e)=>DialogResult=DialogResult.OK,true);
        AcceptButton=apply;
        ActiveControl=rows.FirstOrDefault(c=>c.Enabled);
        RefreshCount();
    }
    internal void SetAll(bool select){
        foreach(var row in rows)if(row.Enabled)row.Checked=select;
    }
    void RefreshCount(){
        uint mask=Mask;
        long size=0;
        for(int j=0;j<rows.Length;j++)if((mask&Packs.Bit(j))!=0)size+=plan.Bytes[j];
        count.Text=new Msg("PacksCount",Packs.Count(mask),Packs.Count(plan.Available))+
                   (size>0?"   /   "+SizeText(size):"");
        Invalidate();
    }
    protected override void Dispose(bool disposing){
        if(disposing)hint.Dispose();
        base.Dispose(disposing);
    }
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);
        if(SystemInformation.HighContrast || plan==null)return;
        var g=e.Graphics;
        var state=g.Save();g.ScaleTransform(UiScale,UiScale);
        using(var amber=new SolidBrush(Amber))
        using(var muted=new SolidBrush(Rule))
        using(var fill=new SolidBrush(Surface))
        using(var well=new SolidBrush(Well)){
            for(int j=0;j<rows.Length;j++){
                int x=32+(j%2)*396,y=160+(j/2)*45;
                g.FillRectangle(fill,x,y,384,40);
                g.FillRectangle(rows[j]!=null&&rows[j].Checked?amber:muted,x,y,3,40);
            }
            g.FillRectangle(well,0,540,844,80);
        }
        g.Restore(state);
    }
}
}
