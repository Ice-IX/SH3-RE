// CampaignRadioMessages.h -- scripted campaign radio messages (date-ordered list read from a
// text file).
#ifndef CAMPAIGNRADIOMESSAGES_H
#define CAMPAIGNRADIOMESSAGES_H

#include "MissionBase.h"

// One radio message (vtable 0x52c554, size 0x34).  Sorted by (year, month, day, hour, minute).
// The campaign messages come from Data/Campaigns/Campaign/messages_en.txt (messages_de.txt for
// German), loaded by CMisUnitsConfig::Init and played by CRadioMessageList::Update in the 91 s
// logic step; the line format is described above CRadioMessageList::Load.  sh3.exe.
struct CCampaignRadioMsg {
    int m_nDeferred;                // +04 1: kept and shown later if the radio reports are off (Update)
    char* m_pszFrom;                // +08 text between '@' marks
    char* m_pszTitle;               // +0c text between '^' marks
    char* m_pszText;                // +10 message body ('|' = new line)
    int m_nYear;                    // +14
    int m_nMonth;                   // +18
    int m_nDay;                     // +1c
    int m_nHour;                    // +20
    int m_nLastDate;                // +24 date the message was last played (Update)
    int m_nLastTime;                // +28 its time
    int m_nMinute;                  // +2c
    float m_fRange;                 // +30 chance in percent that the message is played (default 100)

    CCampaignRadioMsg()
    {
        m_nDeferred = 0;
        m_pszFrom = 0;
        m_pszTitle = 0;
        m_pszText = 0;
        m_nYear = 0;
        m_nMonth = 0;
        m_nDay = 0;
        m_nHour = 0;
        m_nLastDate = 0;
        m_nLastTime = 0;
        m_nMinute = 1;
        m_fRange = 100.0f;
    }
    CCampaignRadioMsg(int year, int month, int day, int hour, int deferred, float range, int minute, char* text,
                      char* from, char* title);
    static void operator delete(void* p); static void operator delete(void *p, char const *, int) { EngFree(p); } virtual ~CCampaignRadioMsg()   // the class operator delete is defined at the end of CampaignRadioMessages.cpp
    {
        if (m_pszText)
            EngFree(m_pszText);
        if (m_pszFrom)
            EngFree(m_pszFrom);
        if (m_pszTitle)
            EngFree(m_pszTitle);
    }
};

// True when e does not sort before m (year, month, day, hour, minute).
inline bool NotBefore(CCampaignRadioMsg* e, CCampaignRadioMsg* m)
{
    int y = e->m_nYear, mo = e->m_nMonth;
    if (y < m->m_nYear)
        return false;
    if (y != m->m_nYear)
        return true;
    if (mo < m->m_nMonth)
        return false;
    if (mo != m->m_nMonth)
        return true;
    int md = m->m_nDay, d = e->m_nDay, mh = m->m_nHour, h = e->m_nHour;
    if (d < md)
        return false;
    if (d != md)
        return true;
    if (h < mh) return false;
    if (h != mh) return true;
    if (e->m_nMinute >= m->m_nMinute) return true; return false;
}

// The message list (vtable 0x52c574, size 0x28).
struct CRadioMessageList {
    TVector<CCampaignRadioMsg*> m_msgs;     // +04
    int m_nNext;                            // +14 next message to play
    TVector<CCampaignRadioMsg*> m_played;   // +18

    CRadioMessageList();
    virtual ~CRadioMessageList();
    void Load(char* file);
    void Seek(int year, int month);
    void Update(intptr_t x, intptr_t y, long date, long time);
};

#endif // CAMPAIGNRADIOMESSAGES_H
