// MenuPages.h -- the menu page classes that Game.cpp registers with the menu runtime
// (TMenuRuntimeClass<T>, ../Menubase/menuruntime.h).  The classes are implemented in the
// game-menu TUs at 0x40a6c0-0x48f010; only the constructor and the size are known here.
// Class names are made from the registered page names; the real ones are unknown.
// (sh3.exe.)  Pages already reconstructed come from their Pages/*.h header; the rest are
// MENU_PAGE_CLASS placeholders: constructor + total object size, the data kept opaque.
#pragma once

#include "menucontrols.h"

#define MENU_PAGE_STANDIN(name, size) class name : public MenuItem { public: name(MenuItem* parent, const char* pageName); virtual MenuItem* CloneItem(MenuItem* parent); private: char _data[(size) - sizeof(MenuItem)]; };
// x64 (D11): no opaque x86-sized stand-in; the page's TMenuRuntimeClass calls name##_New, a factory at the end of
// the page's own .cpp (the real class, its real size).  x86 keeps the stand-in (the same code as before).
#define MENU_PAGE_FACTORY(name) class name; MenuItem* name##_New(MenuItem* parent, const char* pageName); \
    template <> class TMenuRuntimeClass<name> : public CMenuRuntimeClass { public: \
        TMenuRuntimeClass(unsigned int id, const char* n) : CMenuRuntimeClass(id, n) {} \
        virtual MenuItem* Create(MenuItem* parent, const char* n) { return name##_New(parent, n ? n : m_name); } };
#define MENU_PAGE_CLASS(name, size) ENG_X64_OR_X86(MENU_PAGE_FACTORY(name), MENU_PAGE_STANDIN(name, size))

#include "Pages/PageBackground.h"                       // ctor 0x44b020, "Page background", 0x110
// CPageForeground: Pages/PageBackground.h // ctor 0x44af80, "Page foreground", 0x108
#include "Pages/PageMain.h"                             // ctor 0x44b1b0, "Page main", 0x284
#include "Pages/PageGame.h"                             // ctor 0x44bfa0, "Page game", 0x114
#include "Pages/PageEventCamera.h"                      // ctor 0x44d560, "Page event camera", 0x12c
#include "Pages/PageCareer.h"                           // ctor 0x44df30, "Page career", 0x298
#include "Pages/PageCareerMain.h"                       // ctor 0x44f420, "Page career main", 0x2d0
#include "Pages/PageCareerNew.h"                        // ctor 0x450790, "Page career new", 0x228
#include "Pages/PageCareerMenu.h"                       // ctor 0x451110, "Page career menu", 0x4e0
#include "Pages/PageSettingsMenu.h"                     // ctor 0x451c80, "Page settings menu", 0x220
#include "Pages/PageGameplaySettings.h"                 // ctor 0x4520d0, "Page gameplay settings", 0x130
#include "Pages/PageSetPlayerName.h"                    // ctor 0x452550, "Page SetPlayerName", 0x15f0
#include "Pages/PageMessage.h"                          // ctor 0x43d940, "Page message", 0x130
#include "Pages/PageBarracks.h"                         // ctor 0x41fee0, "Page barracks", 0x370c
#include "Pages/PageSettings.h"                         // ctor 0x4532d0, "Page settings", 0x244
#include "Pages/PageAudioSettings.h"                    // ctor 0x453b60, "Page audio settings", 0x15c
#include "Pages/PageSingleMission.h"                    // ctor 0x4543d0, "Page single mission", 0x2984
#include "Pages/PageFinal.h"                            // ctor 0x455040, "Page final", 0x4500
#include "Pages/PageFore.h"                             // ctor 0x4565f0, "Page fore", 0x110
#include "Pages/PageLogs.h"                             // ctor 0x456910, "Page Logs", 0x12c
#include "Pages/PageUboat.h"                            // ctor 0x45a0a0, "Page uboat", 0xc50
#include "Pages/PagePatrolHist.h"                       // ctor 0x462340, "Page PatrolHist", 0x1558
#include "Pages/PageCareerHist.h"                       // ctor 0x463970, "Page CareerHist", 0x550
#include "Pages/PageAwards.h"                           // ctor 0x464800, "Page Awards", 0x164
#include "Pages/PageUboatAces.h"                        // ctor 0x464dd0, "Page UboatAces", 0x1154
#include "Pages/PagePersFiles.h"                        // ctor 0x465840, "Page PersFiles", 0x520
#include "Pages/PageTransfer.h"                         // ctor 0x465b30, "Page Transfer", 0x914
MENU_PAGE_CLASS(CPageNavalAcademy,           0x2a0   )  // ctor 0x466b70, "Page Naval_Academy"
#include "Pages/PageMuseum.h"                           // ctor 0x467000, "Page Museum", 0x6180
#include "Pages/PageLoadCareer.h"                       // ctor 0x468670, "Page Load_Career", 0x14656c
#include "Pages/PageEffects.h"                          // ctor 0x46bca0, "Page Effects", 0x144
#include "Pages/PageCampaign.h"                         // ctor 0x46c2f0, "Page Campaign", 0x2ca4
#include "Pages/PageAcademy.h"                          // ctor 0x46d570, "Page Academy", 0x193c4
#include "Pages/PageSaveInGame.h"                       // ctor 0x46f190, "Page SaveInGame", 0x3c38
#include "Pages/PageReplay.h"                           // ctor 0x4708e0, "Page Replay", 0x128
MENU_PAGE_CLASS(CPageLoadInMission,          0x128   )  // ctor 0x471220, "Page LoadInMission"
MENU_PAGE_CLASS(CPageVideosettings,          0x258   )  // ctor 0x471ad0, "Page Videosettings"
MENU_PAGE_CLASS(CPageCredits,                0x218   )  // ctor 0x472370, "Page credits"
MENU_PAGE_CLASS(CPageSelMission,             0x224   )  // ctor 0x472940, "Page sel mission"
MENU_PAGE_CLASS(CPageUboatUpgr,              0x114   )  // ctor 0x472d50, "Page UboatUpgr"
MENU_PAGE_CLASS(CPageIngameOptions,          0x110   )  // ctor 0x472fc0, "Page ingame options"
MENU_PAGE_CLASS(CPageHelp,                   0x12c   )  // ctor 0x4732c0, "Page help"
MENU_PAGE_CLASS(CPageNavigationMap,          0x120   )  // ctor 0x473e20, "Page navigation map"
MENU_PAGE_CLASS(CPageAttackMap,              0x2d4   )  // ctor 0x473fc0, "Page attack map"
MENU_PAGE_CLASS(CPageInterior,               0x124   )  // ctor 0x474680, "Page interior"
MENU_PAGE_CLASS(CPageExterior,               0x10c   )  // ctor 0x4750c0, "Page exterior"
MENU_PAGE_CLASS(CPageAttackPeriscope,        0x11c   )  // ctor 0x4754a0, "Page attack periscope"
MENU_PAGE_CLASS(CPageObsPeriscope,           0x11c   )  // ctor 0x475510, "Page obs periscope"
MENU_PAGE_CLASS(CPageUZO,                    0x12c   )  // ctor 0x4757d0, "Page UZO"
MENU_PAGE_CLASS(CPageBinocular,              0x118   )  // ctor 0x475870, "Page binocular"
MENU_PAGE_CLASS(CPageCaptainLog,             0x28cc  )  // ctor 0x475e00, "Page captain log"
MENU_PAGE_CLASS(CPageMissionOrder,           0x6120  )  // ctor 0x4766e0, "Page mission order"
MENU_PAGE_CLASS(CPageRadioMessages,          0x10128 )  // ctor 0x477490, "Page radio messages"
MENU_PAGE_CLASS(CPageDeckgun,                0x130   )  // ctor 0x477ca0, "Page deckgun"
MENU_PAGE_CLASS(CPage37mmGun,                0x120   )  // ctor 0x478a00, "Page 37mm gun"
MENU_PAGE_CLASS(CPage20mmGun,                0x124   )  // ctor 0x478b70, "Page 20mm gun"
MENU_PAGE_CLASS(CPageConsole,                0x11c   )  // ctor 0x478d20, "Page Console"
MENU_PAGE_CLASS(CPageRecognitionManual,      0x1b0   )  // ctor 0x4793b0, "Page recognition manual"
MENU_PAGE_CLASS(CPageGuiEventCamera,         0x108   )  // ctor 0x47add0, "Page gui event camera"
MENU_PAGE_CLASS(CPageLayout,                 0x65c   )  // ctor 0x47b710, "Page layout"
#include "Pages/PageTorpedo.h"                          // ctor 0x40a6c0, "Page torpedo", 0x910
#include "Pages/PageShell.h"                            // ctor 0x410820, "Page shell", 0x550
#include "Pages/PageTDC.h"                              // ctor 0x47f8b0, "Page TDC", 0x278
#include "Pages/PageGuiReplay.h"                        // ctor 0x4804e0, "Page Gui Replay", 0x108
#include "Pages/PageStatus.h"                           // ctor 0x480670, "Page status", 0x4f0
#include "Pages/PageNetMain.h"                          // ctor 0x480820, "Page NetMain", 0x120
#include "Pages/PageNetLobby.h"                         // ctor 0x481170, "Page NetLobby", 0x1a0
#include "Pages/PageNetSession.h"                       // ctor 0x482620, "Page NetSession", 0xb44
#include "Pages/PageNetSync.h"                          // ctor 0x485730, "Page net sync", 0x134
#include "Pages/PageNetFinal.h"                         // ctor 0x486450, "Page net final", 0x110
#include "Pages/PageSpectator.h"                        // ctor 0x486800, "Page Spectator", 0x108
#include "Pages/PageNetLogin.h"                         // ctor 0x486970, "Page net login", 0x114
#include "Pages/PageNetSessionSettings.h"               // ctor 0x486eb0, "Page net session settings", 0x108
#include "Pages/PageNetGameSettings.h"                  // ctor 0x487430, "Page net game settings", 0x2a24
#include "Pages/PageNetMissionSettings.h"               // ctor 0x4879e0, "Page net mission settings", 0x1c8
#include "Pages/PageComMain.h"                          // ctor 0x488270, "Page com main", 0x270
#include "Pages/PageComLobby.h"                         // ctor 0x48b7f0, "Page ComLobby", 0x1a0
#include "Pages/GroupComStatus.h"                       // ctor 0x48d250, "Group com status", 0xf4
#include "Pages/PageNetResults.h"                       // ctor 0x48d5d0, "Page net results", 0x10c
#include "Pages/PageNetClassament.h"                    // ctor 0x48f010, "Page net classament", 0x10c
