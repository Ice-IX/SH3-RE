// PageTorpedo.h -- "Page torpedo" (id 0x40000000, 0x910 bytes): the torpedo room page
// (tubes, reloads and the stored torpedoes, dragged between slots).  Implemented in
// PageTorpedo.cpp (0x40a640-0x4107bf); class and member names are reconstructed.
// Part of sh3.exe.  Torpedo types are 0..10; slot frames 11 / 12 are placeholders, 13 empty.
#pragma once

#include <windows.h>
#include <string.h>
#include "../../Kernel/Kernel.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I (its __FILE__ must be "../MessageNet/IMessageNet.h")
#include "menucontrols.h"
class amun_Torpedo;        // Sim/Torpedo.h
class wpn_SubTorpedoSys;   // Sim/SubTorpedoSys.h
#include "NetStream.h"

// The MessageNet stream helpers (NetStream.h CNetStream) with the int forms this TU inlines.
// CNetStream::SerializeUChar (0x4100a0) is first instantiated here (PageTorpedo.cpp).
class CTorpStream : public CNetStream {
public:
    // Inlined into CTorpedoNet::Serialize (0x410110): plain inlines, c2 expands every site by itself (item 200; fableS15).
    inline bool WriteIntRef(const unsigned int& v)
    {
        if (error)
            return false;
        if (pos + 4 > size) {
            error = true;
            return false;
        }
        unsigned int x = v;
        unsigned char* p = buffer + pos;
        p[0] = ((unsigned char*)&x)[3];
        p[1] = ((unsigned char*)&x)[2];
        p[2] = ((unsigned char*)&x)[1];
        p[3] = ((unsigned char*)&x)[0];
        pos += 4;
        return true;
    }
    inline bool ReadIntInl(void* v)
    {
        if (error)
            return false;
        if (pos + 4 > size) {
            error = true;
            return false;
        }
        unsigned int x = *(unsigned int*)(buffer + pos);
        ((unsigned char*)v)[0] = ((unsigned char*)&x)[3];
        ((unsigned char*)v)[1] = ((unsigned char*)&x)[2];
        ((unsigned char*)v)[2] = ((unsigned char*)&x)[1];
        ((unsigned char*)v)[3] = ((unsigned char*)&x)[0];
        pos += 4;
        return true;
    }
    inline void SerializeIntInl(void* v)
    {
        if (writing)
            WriteIntRef(*(int*)v);
        else
            ReadIntInl(v);
    }
};

// The network part of the page (second base at +0x108): it replicates the torpedo room
// between the players.  Vtables 0x51f71c/0x51f6b0/0x51f6a0; several of its inline slots
// are shared with the barracks page (CPageNetObject, PageBarracks.h).
class CTorpedoNet : public MsgNet::CMessage, public MsgNet::ISaveLoad {
public:
    void Unregister() { MsgNet::GetDefaultIDManager()->ReleaseID(m_id); m_id.SetNil(); } CTorpedoNet() : MsgNet::CMessage(true) {}   // implicit virtual destructor (??_G 0x40d5b0): it does not re-store the vptrs.  Unregister: Register's counterpart, inlined by CPageTorpedo::OnClose; declared in front of the constructor because sh3.exe's PageTorpedo.obj names SetNil / GetDefaultIDManager in front of the constructor's MessageNet imports (IAT load order = compile order, sh3exe-link.md fableL8): an in-class inline with these two calls was compiled first.  Its name is ours.
    virtual void* GetInterface(unsigned int iid, unsigned short role)  // 0x40a690
    {
        if (iid == 0xdc4d7b64)
            return static_cast<MsgNet::ISaveLoad*>(this);
        if (iid == 0xef92d140)
            return static_cast<MsgNet::IMessage*>(this);
        return 0;
    }
    virtual unsigned short GetObjectType() { return 0xf0f8; }      // 0x40a640
    virtual MsgNet::SIDNet& GetID() { return m_id; }                // 0x40a650
    virtual void ConfigObject(unsigned int cfg) {}                  // ICF 0x516bd0
    virtual unsigned int GetPhysicalDest() { return 2; } virtual bool OnReceive(MsgNet::IMessenger* messenger) { return true; }   // ICF 0x412db0 / 0x412d80 (IMessage vftables 0x51f6b0/0x51f740 slots 1/12), the CPageNetObject bodies (PageBarracks.h)
    virtual int InstantSave(MsgNet::IMessenger* messenger, char const* const file,
                            char const* const name)                 // 0x40a660
    {
        messenger->Post(static_cast<MsgNet::IMessage*>(this), 0, 0);
        return 1;
    }
    virtual void Serialize(MsgNet::CMsgStream* stream);             // 0x410110
    void Register();                                                // 0x40d540

    int m_28[39];               // +0x28  (page +0x130) frame of each torpedo slot (tubes, slots, reserve)
                                //        = configured type; index map in PageTorpedo.cpp UpdateRoom
    int m_c4[3];                // +0xc4  external total, fore room + fore tubes, aft room + aft tubes
    int m_d0;                   // +0xd0  (page +0x1d8)  fore internal + extra positions
    int m_d4;                   // +0xd4  (page +0x1dc)  aft internal positions
    int m_d8;                   // +0xd8
    int m_dc;                   // +0xdc  (page +0x1e4)  aft external containers
    int m_e0;                   // +0xe0  aft tubes
    int m_e4;                   // +0xe4  fore tubes
    bool m_e8;                  // +0xe8  (page +0x1f0)  auto reload on
    char _pad_e9;
    MsgNet::SIDNet m_id;        // +0xea  (page +0x1f2)
    char _pad_ee[2];
};

class CPageTorpedo : public MenuPage, public CTorpedoNet {
public:
    CPageTorpedo(MenuItem* parent, const char* name);              // 0x40a6c0
    virtual ~CPageTorpedo();                                        // 0x40a750
    // CloneItem 0x40d4b0, GetClassID 0x40d4f0, IsKindOf 0x40d500: MenuPage's inlines.
    virtual int Message(int msg, unsigned int a, unsigned int b);   // 0x40e610
    virtual void Action(float dt);                                  // 0x40de40
    virtual void Draw(void* cam);                                   // 0x40cc30
    virtual void ResetAlpha();                                      // 0x40d610
    virtual void Refresh();                                         // 0x410000
    virtual void SaveScrollOrigin();                                // 0x40a7b0  (finds the controls)
    virtual void OnOpen();                                          // 0x40d7d0
    virtual void OnClose();                                         // 0x40abd0

    void UpdateRoom();                                              // 0x40ac20
    void InitRoom();                                                // 0x40c4b0 (Game.cpp 0x402a70)
    void LoadLayout();                                              // 0x40bba0
    void UpdateUpgrades();                                          // 0x40c1e0
    void UpdateTubes(float dt);                                     // 0x40c400
    void Notify();                                                  // 0x40ab90
    void ResetDrag();                                               // 0x40abb0
    void ShowButtons(int frame);                                    // 0x40cc80
    bool HitTube(float x, float y);                                 // 0x40ccc0
    bool HitReserve(float x, float y);                              // 0x40cd60
    int HitSlot(float x, float y, int first, int last, bool home);  // 0x40cdf0
    int HitSlotAt(float x, float y, int first, int last);           // 0x40ced0
    int HomeHitSlot(float x, float y, int first, int last);         // 0x40cf60
    int HomeHitTubeAft(float x, float y, int first, int last);      // 0x40d000
    int HomeHitReserve(float x, float y, int first, int last);      // 0x40d0a0
    int HomeHitTube(float x, float y, int first, int last);         // 0x40d140
    int HitReserveAt(float x, float y, int first, int last);        // 0x40d1e0
    void ShowDragAt(int idx, MenuItem* item);                       // 0x40d280
    bool IsFull(MenuStatBmpArray* item);                            // 0x40d320
    void ReturnTube();                                              // 0x40d350
    void ReturnSlot();                                              // 0x40d3a0
    void ReturnReserve();                                           // 0x40d410
    void UpdateSlot(int first, int last, int slot, int idx, bool loaded, float t, float scale, int type,
                    int textId, MenuStatBmpArray* item, bool reloading, bool hasTorp,
                    amun_Torpedo* info);                    // 0x40dc00
    void UpdateGroupSlot(amun_Torpedo* info, int group, int idx, bool hasTorp, bool loaded, float t,
                         float scale, bool reloading);              // 0x40dd10
    void HideButtons();                                             // 0x40ddf0
    void ShowInfo(MenuItem* item, MenuStatBmpArray* bmp, int type); // 0x40e490
    void FormatReloadTime(float t, float scale, int type, int slot);    // 0x40d9e0
    void SetSlotText(MenuStatBmpArray* item, int slot, int textId, int unused, bool loaded, bool empty,
                     bool hasTorp, amun_Torpedo* info);       // 0x40daf0

    MenuItem* m_1f8;            // +0x1f8  0x40000003
    sRuntimeInstance* m_1fc;    // +0x1fc  game object 0x07000000
    MenuStatBmpArray* m_200;    // +0x200  0x40000002
    MenuScrollText* m_204;      // +0x204  0x40010001
    MenuStatBmpArray* m_208;    // +0x208  0x40010003
    MenuItem* m_20c;            // +0x20c  0x40010002
    MenuItem* m_210[6];         // +0x210
    // Slot frames (m_228 / m_258 / m_2b4) and the torpedo pictures in them:
    MenuItem* m_228[12];        // +0x228  0x40030001..
    MenuItem* m_258[23];        // +0x258  0x40040001..
    MenuItem* m_2b4[4];         // +0x2b4  0x40050001..
    MenuStatBmpArray* m_2c4[12];    // +0x2c4  0x40030011..  [0..3] aft, [4..11] fore external containers
    MenuStatBmpArray* m_2f4[23];    // +0x2f4  0x40040031..  [0..16] fore room, [17..22] fore tubes
    MenuStatBmpArray* m_350[4];     // +0x350  0x40050011..  [0..1] aft tubes, [2..3] aft room
    MenuItem* m_360;            // +0x360  0x40000004
    MenuItem* m_364;            // +0x364  0x40000005
    MenuItem* m_368;            // +0x368  0x40000006
    MenuItem* m_36c;            // +0x36c  0x40000001
    char m_370[18][0x32];       // +0x370  slot texts (rows 0..17; 1.4b's UpdateGroupSlot also uses rows 18/19, see m_rowX)
    char* SlotRowFixed(int slot) { return (unsigned)(slot - 18) < 2 ? m_rowX[slot - 18] : m_370[slot]; }   // GA-05 part 2 (with StabOn(): the fixed row of a slot)
    bool m_6f4;                 // +0x6f4  a drag is in progress
    char _pad_6f5[3];
    int m_6f8;                  // +0x6f8  dragged item
    int m_6fc;                  // +0x6fc  its group: 0 tubes, 1 slots, 2 reserve (= m_2c4 / m_2f4 / m_350)
    bool m_700;                 // +0x700  the dragged item is a tube
    char _pad_701[3];
    int m_704;                  // +0x704  slot shown in the info box
    int m_708;                  // +0x708  its group
    bool m_70c;                 // +0x70c
    char _pad_70d[3];
    float m_pos1[12][2];        // +0x710  home positions of m_2c4
    float m_pos2[23][2];        // +0x770  home positions of m_2f4
    float m_pos3[4][2];         // +0x828  home positions of m_350
    wpn_SubTorpedoSys* m_848;           // +0x848  the torpedo room of the simulation
    char _pad_84c[0x8c0 - 0x84c];
    MenuCheckBox* m_8c0;        // +0x8c0  0x40000007  auto reload
    int m_8c4;                  // +0x8c4  index of the boat in g_subAmmoCfg
    int m_8c8;                  // +0x8c8  the index the room was built for
    int m_8cc;                  // +0x8cc  the year index it was built for
    MenuStatBmpArray* m_8d0[8]; // +0x8d0  tube lamps: [0..5] fore, [6..7] aft
    MenuItem* m_8f0;            // +0x8f0  0x40040000
    MenuItem* m_8f4[7];         // +0x8f4  0x40000015..  [0] tower picture, [1..6] gun mounts
    char m_rowX[2][0x32];       // +0x910  stage-2 GA-05 part 2: rows 18/19 of the fore external containers 7/8 (slot idx + 8, 1.4b 0x40ddc4), which 1.4b writes over m_6f4.. and m_pos1
};
