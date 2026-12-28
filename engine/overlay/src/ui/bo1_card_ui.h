#pragma once
#if defined(BO1_LOCAL_MODULES) && !defined(KISAK_SP)
struct ScreenPlacement;
struct itemDef_s;
unsigned BO1_EditorProfileIndex();
int BO1_ProfileAt(int seat);
int BO1_ProfileInGame(int clientNum);
void BO1_CardsFrame();
const char *BO1_EditorDisplayName();
bool BO1_IsPersonalCard(const char *menu);
const char *BO1_CardNotice();
bool BO1_SetCardClan(const char *tag);
bool BO1_SetCardStyle(int style);
int BO1_CardStyle();
char *BO1_CardClan();
int BO1_CardBackground(int localClientNum,itemDef_s *item);
void BO1_CardPopup(int localClientNum,int slot,bool team,char *tag,int capacity);
void BO1_ScoreClan(int slot,char *tag,int capacity);
void BO1_DrawRosterEmblem(int localSlot,int wireSeat,float x,float y,float side,char *clan,int clanCapacity);
bool BO1_TestCard(unsigned profile,bool second);
#endif
