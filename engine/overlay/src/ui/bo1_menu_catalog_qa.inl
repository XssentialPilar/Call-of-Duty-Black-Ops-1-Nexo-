// Included inside BO1_BridgeUI only on an isolated test launch after display setup.
// Inspect the definitions without executing menu scripts, reading player dvars,
// evaluating UI expressions, opening a lobby or changing the selected language.
if(std::getenv("NEXO_QA_MENU_CATALOG") && (Named(name,"main_text") ||
    Named(name,"menu_xboxlive") || Named(name,"options_new_pc") || Named(name,"live_flyout"))){
    const unsigned bit=Named(name,"main_text")?1u:Named(name,"menu_xboxlive")?2u:
                       Named(name,"options_new_pc")?4u:8u;
    static unsigned recorded=0;
    static int recordedLanguage=-1;
    if(NexoMenuProbe::active && recordedLanguage!=NexoMenuProbe::locale){
        recorded=0;recordedLanguage=NexoMenuProbe::locale;
    }
    if(!(recorded&bit) && dc->menuCount>0){
        recorded|=bit;
        char path[96];
        if(NexoMenuProbe::active)
            sprintf_s(path,"language-%lu-%02d.tsv",GetCurrentProcessId(),NexoMenuProbe::locales[recordedLanguage]);
        else sprintf_s(path,"menu-audit-%lu-%u.tsv",GetCurrentProcessId(),bit);
        FILE *out=nullptr;
        if(fopen_s(&out,path,"wbx") || !out){
            N4_TestFailure("menu catalog file");
            return;
        }
        auto cell=[&](const char *value){
            if(value)for(;*value;++value)fputc((unsigned char)*value<32?' ':(unsigned char)*value,out);
        };
        int rows=0;
        fprintf(out,"id\tmenu\titem\ttype\tkind\tx\ty\tw\th\tscale\tfit\twidth\theight\tpadding\tkey\ttext\tshared\tbaseline\n");
        for(int m=0;m<dc->menuCount;++m){
            auto *page=dc->Menus[m];
            if(!page || !page->window.name)continue;
            // The directory adapter rewrites stock rows on first open. Run
            // the same adapter in isolation, without firing an action script.
            if(NexoMenuProbe::active && recordedLanguage==0 &&
#ifdef KISAK_MP
               Named(page->window.name,"live_flyout"))
#else
               Named(page->window.name,"menu_xboxlive"))
#endif
                Directory_MenuOpening(0,dc,page);
            fprintf(out,"%d\t",m);cell(page->window.name);
            fprintf(out,"\t-1\t-1\tpage\t0\t0\t0\t0\t0\t0\t0\t0\t0\t\t\t0\t\n");
            for(int i=0;i<page->itemCount;++i){
                auto *entry=page->items[i];
                if(!entry)continue;
                auto *td=Item_GetTextDef(entry);
                if(!td)continue;
                auto r=entry->window.rectClient;
                const auto area=NexoMenuFit::cell(page->window.name,entry,td,r.x,r.w,r.h,
                    [](itemDef_s *peer){return Item_GetTextDef(peer);});
                const bool partitioned=area.width!=r.w;
                r.x=area.x;
                r.w=area.width;
                const bool selector=entry->type==10 || entry->type==11;
                auto record=[&](const char *kind,const char *raw){
                    const bool key=raw && *raw=='@';
                    const char *value=key?LocalLanguage::lookup(raw+1,false):
                        raw?LocalLanguage::menu(raw):nullptr;
                    const bool measure=value && *value && td->textscale>0 && td->textscale<4 &&
                        td->fontEnum>=0 && td->fontEnum<=10 && !strpbrk(value,"\r\n") &&
                        (!(entry->window.staticFlags&0x800000) ||
                         NexoMenuFit::statusRow(page->window.name,entry->type,r.w,r.h)) && r.w>=24 && r.h>=9;
                    auto metric=[&](float scale)->NexoMenuFit::Metrics{
                        auto *face=UI_GetFontHandle(&scrPlaceView[dc->contextIndex],td->fontEnum,scale);
                        if(!face)return {0,0};
                        return {float(UI_TextWidth(value,0,face,scale)),float(UI_TextHeight(face,scale))};
                    };
                    NexoMenuFit::Result fit{};
                    NexoMenuFit::Metrics size{};
                    if(measure){
                        fit=NexoMenuFit::fit(r.w,r.h,entry->window.borderSize,td->textscale,selector,
                                            area.indent,metric);
                        size=metric(fit.scale);
                    }else if(NexoMenuProbe::active && key && value && *value && td->textscale>0 &&
                             td->textscale<4 && td->fontEnum>=0 && td->fontEnum<=10 &&
                             !strpbrk(value,"\r\n") && (r.w<24 || r.h<9)){
                        // A 0x0 or 1x1 anchor is not a constraint. Record the
                        // natural width separately, keeping fit=0 in the TSV.
                        size=metric(td->textscale);
                    }
                    fprintf(out,"%d\t",m);cell(page->window.name);
                    fprintf(out,"\t%d\t%d\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%.4f\t%.4f\t%.0f\t%.0f\t%.1f\t",
                            i,int(entry->type),kind,r.x,r.y,r.w,r.h,td->textscale,fit.scale,size.width,size.height,fit.pad);
                    cell(raw);fputc('\t',out);cell(value);
                    fprintf(out,"\t%d\t",int(partitioned));
                    if(fit.pad>0 && size.height>0 && r.h<=32 && !(entry->window.staticFlags&0x800000) &&
                       (selector || entry->type==3 || NexoMenuFit::localizedRow(page->window.name,r.w,r.h))){
                        const float base=float(Item_GetTextPlacementY(td->textAlignMode&12,td->textaligny,r.h,size.height));
                        fprintf(out,"%.2f",NexoMenuFit::baseline(base,0,r.h,size.height));
                    }
                    fputc('\n',out);++rows;
                };
                if(entry->dataType==10 && td->textTypeData.focusItemDef){
                    const auto *list=Item_GetMultiDef(entry);
                    if(list && list->count>0 && list->count<=32){
                        for(int k=0;k<list->count;++k)record("choice",list->dvarList[k]);
                        continue;
                    }
                }
                if(td->textExpData){
                    record("expression",nullptr);
                    // RPN type 0 is an authored constant. Do not execute ops or
                    // inspect runtime operands (input fields, aliases or dvars).
                    const auto &expr=td->textExpData->textExp;
                    if(expr.rpn && expr.numRpn>0 && expr.numRpn<=1024)
                    for(int n=0;n<expr.numRpn;++n){
                        const auto &token=expr.rpn[n];
                        if(token.type==3)break;
                        if(token.type!=0 || token.data.constant.dataType!=VAL_STRING)continue;
                        const char *literal=token.data.constant.internals.string;
                        if(!literal)continue;
                        if(*literal=='@')++literal;
                        const size_t len=strnlen(literal,128);
                        if(len<4 || len>=128 || !memchr(literal,'_',len) ||
                           strspn(literal,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=len)continue;
                        char ref[130];
                        sprintf_s(ref,"@%s",literal);
                        record("operand",ref);
                    }
                }
                else if(td->text && *td->text=='@')record("key",td->text);
                else if(entry->dvar || (entry->type!=1 && entry->type!=3))record("dynamic",nullptr);
                else if(td->text && *td->text)record("literal",td->text);
            }
        }
        if(ferror(out))N4_TestFailure("menu catalog write");
        fclose(out);
        BO1_Trace(va("Menu catalog %s pages=%d rows=%d",path,dc->menuCount,rows));
    }
}
if(!std::strcmp(scenario,"menu-languages"))return;
