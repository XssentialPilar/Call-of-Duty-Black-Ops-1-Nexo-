// In the same centred 480-line virtual space as the BO1 lobby. Every
// key, active outline and hit region uses the same grid geometry.
namespace Osk {
static void accent(float x,float y,float w,float h,float alpha=1.f){
    const float c[]={NexoLan::zombies?1.f:.13f,NexoLan::zombies?.55f:.84f,NexoLan::zombies?.15f:1.f,alpha};
    UI_FillRect(&scrPlaceFull,x,y,w,h,2,2,c);
}
// Centre the rasterized ink, not the typographic advance. BO1 places
// text at a baseline, with different bearings for punctuation and accents.
static void center(float x,float middle,float w,const char *s,float scale=.35f,bool dark=false){
    if(!s || !*s)return;
    auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
    if(!font)return;
    const float width=float(UI_TextWidth(s,128,font,scale));
    if(width>w)scale*=w/width;
    const float unit=float(R_NormalizedTextScale(font,scale));
    const bool single=!s[1];
    const auto *g=R_GetCharacterGlyph(font,single?static_cast<unsigned char>(*s):'H');
    if(!g)return;
    float cx=single?unit*(float(g->x0)+.5f*g->pixelWidth):.5f*UI_TextWidth(s,128,font,scale);
    float cy=unit*(float(g->y0)+.5f*g->pixelHeight);
    const float tint=dark?.035f:1.f,col[]={tint,tint,tint,1.f};
    UI_DrawText(&scrPlaceFull,const_cast<char*>(s),128,font,x+w*.5f-cx,middle-cy,2,2,scale,col,0);
}
static void arrow(float x,float y,int direction,bool dark=false){
    const float l=dark?0.f:1.f,col[]={l,l,l,1};
    if(direction>=2){NexoArrows::draw(x,y,12,direction==3,col);return;}
    if(auto *mat=sharedUiInfo.assets.dvarlistArrowRight)
        UI_DrawHandlePicRotated(&scrPlaceFull,x-6,y-6,12,12,2,2,col,direction?90.f:-90.f,mat);
}
static float glyph(size_t pos,float x,bool paint){
    // Never format credentials through va(), markup, localization or dvars.
    // A single rendered glyph cannot trigger BO1's ^-colour/icon parser.
    char labelText[16]="*";
    if(!password() || edit.visible){
        const auto *p=reinterpret_cast<const unsigned char *>(value()+pos);
        const size_t n=following(pos)-pos;
        unsigned scalar=*p;
        if(n>1){
            scalar&=(1u<<(7-n))-1;
            for(size_t j=1;j<n;++j)scalar=(scalar<<6)|(p[j]&63);
        }
        // Use exactly the same UTF-8 decoder and fallback atlas as HUD text.
        // Keep a readable code point for absent glyphs, without editing the field.
        if(scalar>=32 && scalar<=0xffff && (scalar<=255 || NexoType::find(NexoUtf::mark|scalar))){
            labelText[NexoUtf::encode(scalar,labelText)]=0;
        }else std::snprintf(labelText,sizeof labelText,"U+%04X",scalar);
    }
    const float scale=labelText[0]=='U' && labelText[1]=='+'?.26f:.40f;
    auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
    const float w=font?(std::max)(3.f,float(UI_TextWidth(labelText,15,font,scale))):8.f;
    if(paint){
        if(password() && !edit.visible)center(x,-51.5f,w,labelText,scale);
        else text(x,-43,labelText,w+.5f,scale);
    }
    SecureZeroMemory(labelText,sizeof labelText);
    return w;
}
static int field(float mouse,bool paint){
    const float right=password()?84.f:nameInput()?110.f:167.f;
    const size_t end=length(),caret=edit.cursor;
    size_t start=caret;
    float available=right+164.f;
    // The visible window is bounded independently of the 1 MiB input.
    // Leave room for at least one glyph on the right of an interior caret.
    if(caret<end)available-=glyph(caret,0,false);
    while(start){
        const auto p=previous(start);
        const float w=glyph(p,0,false);
        if(w>available)break;
        available-=w;start=p;
    }
    const auto lo=(std::min)(edit.cursor,edit.anchor),hi=(std::max)(edit.cursor,edit.anchor);
    float x=-166.f;
    size_t pos=start;
    if(paint && start)NexoArrows::draw(-171,-50,10,false,colorWhite);
    for(;;){
        if(paint && pos==caret && (GetTickCount()/480)%2==0)accent(x-1,-62,1.2f,21);
        if(pos==end)break;
        const float w=glyph(pos,x,false);
        if(x+w>right){if(paint)NexoArrows::draw(right+3,-50,10,true,colorWhite);break;}
        if(!paint && mouse<x+w*.5f)break;
        if(paint){
            if(pos>=lo && pos<hi)accent(x,-63,w,23,.42f);
            glyph(pos,x,true);
        }
        x+=w;
        pos=following(pos);
    }
    return int(pos);
}
static int fieldHit(float px){return field(px,false);}
static const char *keyLabel(int i,char (&key)[4]){
    if(i<40){
        key[NexoUtf::encode(character(i),key)]=0;
        if(i>=10 && nameInput() && edit.layer==Layer::Symbols){
            if(key[0]=='-')return LocalLanguage::caption("-   Hyphen","-   Guion");
            if(key[0]=='_')return LocalLanguage::caption("_   Underscore","_   Guion bajo");
            if(key[0]=='.')return LocalLanguage::caption(".   Period",".   Punto");
        }
        return key;
    }
    switch(i){
        case ShiftKey:return edit.layer!=Layer::Symbols && edit.shift==Shift::Locked?"ABC":nullptr;
        case Symbols:return edit.layer==Layer::Symbols?"ABC":nameInput()?"- _":"@#:";
        case Accents:return edit.layer==Layer::Accents?"ABC":book(language)?languageName():"\xe0";
        case Space:return LocalLanguage::caption("Space","Espacio");
        case LanguageKey:return languageName();
        case Erase:return LocalLanguage::caption("Delete","Borrar");
        case Paste:return LocalLanguage::caption("Paste","Pegar");
        case Options:return "...";
        case Control:return edit.stickCursor?LocalLanguage::menu("Cursor"):LocalLanguage::caption("Keys","Teclas");
        case Done:return LocalLanguage::caption("Done","Listo");
        default:return nullptr;
    }
}
static void button(int i,int port){
    const float x=leftKey+(i%10)*pitch,y=keyY+(i/10)*step,w=pitch*span(i)-3.f;
    const bool active=i==edit.cell;
    const bool done=i==Done;
    const bool current=(i==Symbols && edit.layer==Layer::Symbols) ||
        (i==Accents && edit.layer==Layer::Accents) ||
        (i==ShiftKey && edit.layer!=Layer::Symbols && edit.shift!=Shift::Lower);
    // White focus and dark legends match the lobby's selected row.
    // The mode stripe is independent of pointer focus.
    if(active)box(x,y,w,21,.98f,1);
    else if(done)accent(x,y,w,21,.94f);
    else{
        box(x,y,w,21,i<40?.18f:.085f,1);
        box(x,y,w,.7f,.19f,1);
        box(x,y+20,w,1,.28f);
    }
    if(current || active)accent(x,y+19.5f,w,1.5f);
    char key[4]{};
    const char *caption=keyLabel(i,key);
    const int hint=i==ShiftKey?8:(i==Accents && password()) || (i==Symbols && nameInput())?10:
        i==Space?3:i==Erase?2:i==LeftKey?6:i==RightKey?7:i==Control?11:i==Done?9:-1;
    const bool marked=port>=0 && hint>=0 && available(i);
    if(marked){
        char control[12];label(port,hint,control);
        text(x+1.f,y+8.f,control,9,.20f);
    }
    const float mid=x+w*.5f;
    const bool dark=active || done;
    if(caption){
        const float size=i<40?(span(i)>1 && nameInput()?.295f:.365f):i==Paste?.249f:i==Space||done?.337f:i==Options?.36f:.286f;
        const float margin=marked?8.f:2.f;
        if(i==Options){
            for(int j=-1;j<=1;++j)box(mid+5*j-1,y+9.5f,2,2,1,dark?0.f:1.f);
        }else{
            // The underscore belongs below the hyphen even on very small keys.
            const float opticalOffset=i<40 && key[0]=='_' && !caption[1]?3.0f:0.f;
            center(x+margin,y+10.5f+opticalOffset,w-margin*2,caption,size,dark);
        }
    }else if(i==ShiftKey){
        arrow(mid,y+8,0,dark);
        box(mid-2,y+10,5,5,1,dark?0.f:1.f);
    }else if(i>=EndKey && i<=RightKey)arrow(mid,y+10.5f,i==EndKey?1:i==HomeKey?0:i==LeftKey?2:3,dark);

}
static void form(int port){
    const bool es=spanish();
    const bool player=page==Page::Name && action==Action::Guest;
    if(!IN_IsForegroundWindow())edit.visible=false;
    const char *title=edit.localProfile?(LocalLanguage::caption("LOCAL PROFILE","PERFIL LOCAL")):
        page==Page::InputName?(LocalLanguage::caption("PUBLIC PLUTONIUM PROFILE","PERFIL PUBLICO DE PLUTONIUM")):password()?(inputOpen()?(LocalLanguage::menu("PASSWORD")):(LocalLanguage::caption("MATCH PASSWORD","CLAVE DE SALA"))):
        direct()?(LocalLanguage::caption("JOIN BY IP","UNIRSE POR IP")):player?va(LocalLanguage::caption("PLAYER %d NAME","NOMBRE DEL JUGADOR %d"),guest+1):
        (LocalLanguage::caption("PLAYER NAME","NOMBRE DE JUGADOR"));
    modalFrame(-199,-157,398,330);
    text(-176,-131,title,352,.51f,false,6);
    const char *desc=edit.localProfile?profileRule():page==Page::InputName?(LocalLanguage::caption("Profile name","Nombre de perfil")):
        page==Page::HostKey?(LocalLanguage::caption("Leave blank for an open match.","Deja el campo vacio para jugar sin clave.")):
        page==Page::GuestKey?(LocalLanguage::caption("Enter the host's password.","Escribe la clave del anfitrion.")):
        direct()?(LocalLanguage::caption("IPv4 and optional port   192.168.1.20:3074","IPv4 y puerto opcional   192.168.1.20:3074")):
        password()?(LocalLanguage::caption("Enter your password.","Introduce la clave.")):
        player?(LocalLanguage::caption("Choose a name for this local player.","Elige un nombre para este jugador local.")):
        (LocalLanguage::caption("Enter a name for this match.","Elige un nombre para esta partida."));
    text(-176,-80,desc,352,.35f);
    box(-176,-67,352,31,.74f);
    box(-176,-67,352,1,.75f,1);
    box(-176,-37,352,1,.55f,1);
    box(-176,-66,1,29,.40f,1);
    box(175,-66,1,29,.40f,1);
    field(0,true);
    if(nameInput())text(168,-45,va("%u / %u",unsigned(length()),unsigned(limit())),49,.29f,false,0,true,.82f);
    if(password()){
        char show[12]="F2";
        if(port>=0)label(port,4,show);
        if(hovered==Reveal || edit.visible)accent(92,-66,83,29,.34f);
        else box(92,-66,83,29,.16f,1);
        center(94,-51.5f,79,va("%s  %s",show,edit.visible?(LocalLanguage::caption("Hide","Ocultar")):(LocalLanguage::caption("Show","Mostrar"))),.29f);
    }
    box(-176,-24,352,181,.35f);
    box(-176,-24,352,23,.44f);
    if(*message)text(-165,-8,message,330,.27f);
    else{
        const char *mode=edit.list==List::Language?(LocalLanguage::caption("LANGUAGE","IDIOMA")):
            edit.list==List::Options?(LocalLanguage::caption("OPTIONS","OPCIONES")):
            direct()?"IPv4":edit.layer==Layer::Symbols?(LocalLanguage::caption("SYMBOLS","SIMBOLOS")):
            bookOpen()?va("%s   %d / %d",languageName(),edit.bookPage+1,pageCount(language)):
            edit.layer==Layer::Accents?(LocalLanguage::caption("ACCENTS","ACENTOS")):
            layouts[int(language)].mode;
        text(-165,-8,mode,132,.27f,false,0,false,.82f);
        if(edit.list==List::None){
            const char *hint=direct()?(LocalLanguage::caption("Default port   3074","Puerto predeterminado   3074")):
                password()?(LocalLanguage::caption("Case sensitive","Distingue mayusculas")):
                edit.localProfile?(LocalLanguage::caption("Include a letter or number","Incluye una letra o un numero")):
                page==Page::InputName?(LocalLanguage::caption("Letters, numbers, space, - _","Letras, numeros, espacio, - _")):
                (LocalLanguage::caption("Letters, numbers, space, . - _","Letras, numeros, espacio, . - _"));
            if(port>=0)hint=edit.stickCursor?(LocalLanguage::caption("Stick   Move cursor","Stick   Mover cursor")):
                (LocalLanguage::caption("Stick   Select key","Stick   Elegir tecla"));
            text(165,-8,hint,216,.26f,false,0,true,.78f);
        }
    }
    if(edit.list!=List::None){
        for(int i=0;i<count();i++){
            if(edit.list==List::Language){
                const float x=i>=rowsPerColumn?0.f:leftKey;
                const float y=keyY+layoutPitch*(i%rowsPerColumn);
                const bool selected=i==edit.choice;
                if(selected)accent(x,y,163,layoutPitch-1,.96f);
                else box(x,y,163,layoutPitch-1,.1f,1);
                center(x+2,y+9.75f,23,layouts[i].code,.264f,selected);
                center(x+26,y+9.75f,124,option(i),.30f,selected);
                if(i==int(language))center(x+150,y+10,12,"*",.31f,selected);
                continue;
            }
            float y=keyY+step*i;
            const bool hot=i==edit.choice;
            if(hot)accent(leftKey,y,330,21,.96f);
            else box(leftKey,y,330,21,.1f,1);
            text(leftKey+8,y+15,option(i),302,.32f,hot);
        }
    }else{
        for(int i=0;i<60;i++){
            if(available(i))button(i,port);
            else if(nameInput() && ((i<40 && character(i)) || i==Accents || (edit.localProfile && i==Space))){
                button(i,port);
                box(leftKey+(i%10)*pitch,keyY+(i/10)*step,pitch*span(i)-3.f,21,.56f);
            }
        }
        if(nameInput() && edit.layer==Layer::Symbols){
            center(-165,76,330,LocalLanguage::caption("Select ABC to return to letters.","Pulsa ABC para volver a las letras."),.28f);
        }else if(direct()){
            text(-165,72,LocalLanguage::caption("Local network address","Direccion de red local"),330,.28f,false,0,false,.72f);
            text(-165,90,"192.168.1.20:3074",330,.30f);
        }
    }
    char choose[12]="Enter",cancel[12]="Esc";
    if(port>=0){label(port,0,choose);label(port,1,cancel);}
    text(-270,210,va("%s  %s",choose,port>=0 || edit.list!=List::None?(LocalLanguage::caption("Select","Elegir")):(LocalLanguage::caption("Done","Listo"))),88,.31f);
    text(-174,210,va("%s  %s",cancel,LocalLanguage::caption("Back","Volver")),90,.31f);
    if(port<0)text(268,210,LocalLanguage::caption("F1  Options     Home / End  Cursor","F1  Opciones     Inicio / Fin  Cursor"),254,.28f,false,0,true,.84f);
}
} // namespace Osk
