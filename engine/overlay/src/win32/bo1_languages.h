#pragma once
namespace LocalLanguage {
enum Kind { Game, Voice, Subtitle };
// Bind font lookup to the originating track through layout, wrapping and
// draw-command submission. The renderer consumes and clears this private
// bit before interpreting the original T5 text flags.
inline constexpr int captionCommand=0x20000000;
inline thread_local bool captionFonts=false;
struct FontScope {
    const bool saved;
    explicit FontScope(bool dialogue):saved(captionFonts){if(dialogue)captionFonts=true;}
    ~FontScope(){captionFonts=saved;}
};
constexpr int count=20;
constexpr int latinAmerica=19;
const char *identifier(int index);
const char *assetLanguage(const char *requested);
const char *systemText(const char *key);
bool spanish();
bool enabled();
bool bundled(int i);
bool extensions(int i);
bool selectable(Kind k,int i);
const char *menu(const char *en);
const char *caption(const char *en,const char *es);
unsigned textRevision();
void refresh();
bool mapLanguage(const char *name);
void scan();
int display();
int current(Kind kind);
bool installed(Kind kind,int index);
const char *label(int index);
const char *trackText(unsigned row);
bool choose(Kind kind,int index);
const char *lookup(const char *key,bool subtitle);
bool dub(const char *name,char *dest,int size);
int speechStream(const char *path);
int voicePath(const char *name);
bool hasVoice(int index,const char *name);
}
