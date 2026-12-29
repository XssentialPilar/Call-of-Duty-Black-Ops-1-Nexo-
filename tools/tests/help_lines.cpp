#include <ui/bo1_help_lines.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

static int measured(const char *text){
    int result=0;
    while(*text){
        const auto *p=reinterpret_cast<const unsigned char*>(text);
        int step=1;
        unsigned cp=*p;
        if(cp>=128)cp=NexoUtf::decode(*p,p[1],p[1]?p[2]:0,step);
        assert(cp!=0);
        result+=cp>=0x3000?12:cp==' '?2:cp=='i'?3:7;
        text+=step;
    }
    return result;
}
int main(){
    struct Glyph {unsigned short letter;} glyphs[99]{};
    struct Face {int glyphCount;Glyph *glyphs;} face{99,glyphs};
    glyphs[96].letter=0xab;glyphs[97].letter=0xe9;glyphs[98].letter=0xfa;
    assert(NexoUtf::glyphKey(&face,'A')=='A' && NexoUtf::glyphKey(&face,3)==3);
    assert(NexoUtf::glyphKey(&face,0xab)==0xab && NexoUtf::glyphKey(&face,0xfa)==0xfa);
    assert(NexoUtf::glyphKey(&face,0xbb)==(NexoUtf::mark|0xbb));
    assert(NexoUtf::glyphKey(&face,0xa1)==(NexoUtf::mark|0xa1));
    assert(NexoUtf::glyphKey(&face,0xe9)==0xe9);
    assert(NexoUtf::glyphKey(&face,0xff)==(NexoUtf::mark|0xff));
    assert(NexoUtf::glyphKey(&face,0x12345)==0x12345);
    face.glyphCount=96;
    assert(NexoUtf::glyphKey(&face,0xab)==(NexoUtf::mark|0xab));
    char line[112];
    auto split=[&](const char *s,int b=18){return NexoFit::helpLines(s,line,b,measured);};
    assert(!split(nullptr));
    assert(!split("One",21));
    assert(!split("Unbroken"));
    assert(!split("a^1 green"));
    assert(!split("a\nb"));
    assert(!split("word \xe2"));
    assert(!split("word \xc0\x81"));
    const char *tail=split("Easy   ABC XYZ");
    assert(tail && !strcmp(line,"Easy") && !strcmp(tail,"ABC XYZ"));
    assert(split("Caf\xc3\xa9 Ole") && !strcmp(line,"Caf\xc3\xa9"));
    std::string longText(116,'z');longText[40]=' ';
    assert(!split(longText.c_str()));
    const char *cases[]={
        "W\xc3\xa4hle dein Spiel im lokalen Netzwerk.",
        "\xe5\x8a\xa0\xe5\x85\xa5\xe3\x80\x82\xe6\x88\xbf\xe9\x97\xb4",
        "\xe3\x80\x8c\xe3\x82\xb2\xe3\x83\xbc\xe3\x83\xa0\xe3\x80\x8d\xe3\x81\xa7\xe9\x81\x8a\xe3\x81\xb6",
        "D\xc3\xa9" "fense de la zone de jeu",
        "Busca una partida en tu red local.",
        "Play a custom game over the local network.",
    };
    int checks=0;
    for(auto *s:cases)for(int limit=1;limit<=measured(s)+1;limit++){
        auto *second=split(s,limit);
        if(measured(s)<=limit){assert(!second);continue;}
        assert(second && *line && *second);
        assert(std::string(line)+second==s || std::string(line)+" "+second==s);
        assert(second[0]!=' ' && line[strlen(line)-1]!=' ');
        assert(strncmp(second,"\xe3\x80\x82",3)!=0 && strncmp(second,"\xe3\x80\x8d",3)!=0);
        assert(strncmp(second,"\xe3\x83\xbc",3)!=0);
        assert(measured(second)>0 && measured(line)>0);
        checks++;
    }
    std::printf("Caption wrapping PASS (%d checks)\n",checks);
}
