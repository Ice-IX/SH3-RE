// NetworkMonitor.cpp - the "Network.Monitor" render controller (Multiplayer.act, 0x10008b10-0x100091d3;
// no __FILE__ string: the file name is a reconstruction).  It plots the messenger's traffic per
// frame (messages and bytes, written and received) over the last 462 frames.
// Controllers: no /GS (DrawGraph's two 1 KB text buffers have no cookie; docs/multiplayer.md).
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "MultiplayerShared.h"

#define NETWORKMONITOR_CLASSID 0x84297619
#define NETWORKMONITOR_FRAMES  462

// The vftable keeps sRenderController's GetClassID/IsKindOf (Kernel thunks): only the runtime
// class has the class ID.
class NetworkMonitor : public sRenderController
{
public:
    unsigned int m_RecvMsgs[NETWORKMONITOR_FRAMES];     // +0x40
    unsigned int m_WrittenMsgs[NETWORKMONITOR_FRAMES];  // +0x778
    unsigned int m_RecvBytes[NETWORKMONITOR_FRAMES];    // +0xEB0
    unsigned int m_WrittenBytes[NETWORKMONITOR_FRAMES]; // +0x15E8
    float        m_Times[NETWORKMONITOR_FRAMES];        // +0x1D20  messenger time of the sample
    int  m_nIndex;                              // +0x2458  current frame slot
    bool m_bShow;                               // +0x245C

    NetworkMonitor(sRuntimeInstance **list);
    void Sample(unsigned int *msgs, unsigned int *bytes, MsgNet::SNetStats s)
    {
        msgs[m_nIndex] = s.count;
        bytes[m_nIndex] = s.bytes;
    }
    virtual ~NetworkMonitor() {}
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void DrawGraph(sCamera *cam, unsigned int *values, float *times, int index, int count,
                           unsigned int color, char *label, int y, bool bytes);
    virtual void DrawBar(sCamera *cam, int x, int y, unsigned int value, unsigned int max, unsigned int color);
};

class NetworkMonitorClass : public CRuntimeProps
{
public:
    NetworkMonitorClass() { ExportClass("Network.Monitor", "Network Monitor runtime", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return NETWORKMONITOR_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == NETWORKMONITOR_CLASSID || sAutoList::IsKindOf(classID); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new NetworkMonitor(list);
    }
};

NetworkMonitorClass g_NetworkMonitorClass;     // 0x1005f94c (dynamic initializer 0x1004d8c0)

// FUNCTION: MULTIPLAYER 0x10008b50
NetworkMonitor::NetworkMonitor(sRuntimeInstance **list) : sRenderController(list)
{
    running = true;
    m_bShow = false;
    m_nIndex = 0;
    for (int i = 0; i < NETWORKMONITOR_FRAMES; i++) {
        m_RecvMsgs[i] = 0;
        m_WrittenMsgs[i] = 0;
        m_RecvBytes[i] = 0;
        m_WrittenBytes[i] = 0;
        m_Times[i] = 0;
    }
}

// FUNCTION: MULTIPLAYER 0x10008bb0
bool NetworkMonitor::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (m_bShow) {
        DrawGraph(cam, m_WrittenMsgs, m_Times, m_nIndex, NETWORKMONITOR_FRAMES, 0xFF0000FF, "Written MESSAGES:", 750, false);
        DrawGraph(cam, m_WrittenBytes, m_Times, m_nIndex, NETWORKMONITOR_FRAMES, 0xFF0000FF, "Written BYTES:", 590, true);
        DrawGraph(cam, m_RecvMsgs, m_Times, m_nIndex, NETWORKMONITOR_FRAMES, 0xFFFF, "Received MESSAGES:", 430, false);
        DrawGraph(cam, m_RecvBytes, m_Times, m_nIndex, NETWORKMONITOR_FRAMES, 0xFFFF, "Received BYTES:", 270, true);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10008c90
void NetworkMonitor::Action(float dt)
{
    sInput *in = sInput::Input;
    if (in->keys[MP_VK_F10] > in->prevKeys[MP_VK_F10] && in->keys[MP_VK_CONTROL] != 0.0f)
        m_bShow = !m_bShow;
    MsgNet::IMessenger *messenger = (MsgNet::IMessenger *)MsgNet::GetDefaultMessenger();
    if (!messenger) {
        Trace("CNetworkMonitor: Action(): No messenger!");
        return;
    }
    m_nIndex++;
    if (m_nIndex >= NETWORKMONITOR_FRAMES)
        m_nIndex = 0;
    Sample(m_RecvMsgs, m_RecvBytes, messenger->GetRecvStats(false));
    Sample(m_WrittenMsgs, m_WrittenBytes, messenger->GetSendStats(false));
    m_Times[m_nIndex] = messenger->GetTime();
}

// FUNCTION: MULTIPLAYER 0x10008d90
void NetworkMonitor::DrawGraph(sCamera *cam, unsigned int *values, float *times, int index, int count,
                               unsigned int color, char *label, int y, bool bytes)
{
    char stats[1024];
    char text[1024];
    int x = 0;
    unsigned int max = values[0];
    float sum = (float)values[0];
    for (int i = 1; i < count; i++) {
        if (values[i] > max)
            max = values[i];
        sum += (float)values[i];
    }
    if (max == 0)
        max = 1;
    float elapsed = times[index] - times[(index + 1) % count];
    if (elapsed <= 0.0f)
        elapsed = 1.0f;
    float perSec = sum / elapsed;
    float avg = sum / count;
    strcpy(text, label);
    if (bytes)
        sprintf(stats, "  [MAX=%.3fKB/frame, AVG=%.3fKB/frame]  [AVG=%.3fKB/sec]",
                (float)max / 1024.0f, avg / 1024.0f, perSec / 1024.0f);
    else
        sprintf(stats, "  [MAX=%uMSGS/frame, AVG=%.2fMSGS/frame]  [AVG=%.3fMSGS/sec]", max, avg, perSec);
    strcat(text, stats);
    cam->WriteText(50, y, -1, text, color, -1);
    for (int i = index + 1; i < count; i++, x += 2) {
        DrawBar(cam, x + 50, y - 10, values[i], max, color);
    }
    for (int i = 0; i <= index; i++, x += 2) {
        DrawBar(cam, x + 50, y - 10, values[i], max, color);
    }
}

// FUNCTION: MULTIPLAYER 0x100090a0
void NetworkMonitor::DrawBar(sCamera *cam, int x, int y, unsigned int value, unsigned int max, unsigned int color)
{
    unsigned int pixels = value * 120 / max;
    if (value > max)
        Trace("Hmmm... bigger!! uPixels=%u, uMax=%u", value, max);
    cam->BeginLines(false);
    float y0 = (float)(y - 120);
    float y1 = (float)(pixels + y - 120);
    int px = x;
    for (int i = 0; i < 2; i++, px++) {
        cam->MoveTo2D((float)px, y0, color);
        cam->LineTo2D((float)px, y1, color);
    }
    cam->EndLines();
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: MULTIPLAYER 0x10008b10
// NetworkMonitorClass::GetClassID
// FUNCTION: MULTIPLAYER 0x10008b20
// NetworkMonitorClass::IsKindOf
// FUNCTION: MULTIPLAYER 0x10009160
// NetworkMonitorClass::CreateInstance
// FUNCTION: MULTIPLAYER 0x10009190
// ??_GNetworkMonitorClass
// FUNCTION: MULTIPLAYER 0x100091b0
// ??_GNetworkMonitor
// FUNCTION: MULTIPLAYER 0x1004d8c0
// dynamic initializer of g_NetworkMonitorClass
// FUNCTION: MULTIPLAYER 0x1004de20
// atexit destructor thunk of g_NetworkMonitorClass
