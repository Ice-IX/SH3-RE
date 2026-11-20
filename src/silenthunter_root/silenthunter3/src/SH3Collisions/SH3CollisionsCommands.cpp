// SH3CollisionsCommands.cpp - the "SH3CollisionsCommands" runtime instance (SH3Collisions.act,
// 0x1000a0d0-0x1000a24c; the image has no __FILE__ strings, so the file name is a reconstruction;
// the class name is attested by its runtime class).  A list of command objects owned (and
// deleted) by the instance; SH3ColManager creates it by name (0x1000d5de).
#include "../Kernel/Kernel.h"
#include "../property/property.h"

// FITTED: the layout and code of a VC7.1 std::vector<T *> (allocator, first, last, end).  The
// real std::vector does not inline _Buy(0) into the constructors as the original does.
template <class T> class TPtrVector
{
public:
    int _Alval;
    T **_Myfirst, **_Mylast, **_Myend;

    TPtrVector() { _Myfirst = 0, _Mylast = 0, _Myend = 0; }
    ~TPtrVector()
    {
        if (_Myfirst != 0)
            EngFree(_Myfirst);
        _Myfirst = 0, _Mylast = 0, _Myend = 0;
    }
    unsigned int size() const { return _Myfirst == 0 ? 0 : _Mylast - _Myfirst; }
    struct iterator
    {
        T **_Myptr;
        iterator(T **p) : _Myptr(p) {}
        T *&operator*() const { return *_Myptr; }
        iterator &operator+=(int n) { _Myptr += n; return *this; }
        iterator operator+(int n) const { iterator tmp = *this; return tmp += n; }
    };
    iterator begin() { return iterator(_Myfirst); }
    T *&operator[](unsigned int i) { return *(begin() + i); }
};

#define SH3COLLISIONSCOMMANDS_CLASSID 0x394B14F2

class SH3CollisionsCommands : public sRuntimeInstance
{
public:
    TPtrVector<sVirtual> m_commands;         // +0x18  owned command objects (deleted with the instance)

    SH3CollisionsCommands(sRuntimeInstance **list) : sRuntimeInstance(list) {}
    SH3CollisionsCommands(SH3CollisionsCommands &other) : sRuntimeInstance(other) {}
    virtual ~SH3CollisionsCommands();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone() { return new SH3CollisionsCommands(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
};

// the class name, also used by SH3ColManager (.data 0x100200f4)
char g_szSH3CollisionsCommands[] = "SH3CollisionsCommands";     // FITTED name

class SH3CollisionsCommandsClass : public sRuntimeClass
{
public:
    SH3CollisionsCommandsClass() : sRuntimeClass(g_szSH3CollisionsCommands, 0, (RuntimeCategory)1002) {}
    virtual unsigned int GetClassID() { return SH3COLLISIONSCOMMANDS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new SH3CollisionsCommands(list);
    }
};

SH3CollisionsCommandsClass g_SH3CollisionsCommandsClass;

// FUNCTION: SH3COLLISIONS 0x1000a0d0
sRuntimeClass *SH3CollisionsCommands::GetRuntimeClass() { return &g_SH3CollisionsCommandsClass; }

// FUNCTION: SH3COLLISIONS 0x1000a0e0
unsigned int SH3CollisionsCommands::GetClassID() { return SH3COLLISIONSCOMMANDS_CLASSID; }

// FUNCTION: SH3COLLISIONS 0x1000a0f0
bool SH3CollisionsCommands::IsKindOf(unsigned int classID) { return classID == SH3COLLISIONSCOMMANDS_CLASSID || sRuntimeInstance::IsKindOf(classID); }

// FUNCTION: SH3COLLISIONS 0x1000a120
SH3CollisionsCommands::~SH3CollisionsCommands()
{
    for (unsigned int i = 0; i < m_commands.size(); i++)
        if (m_commands[i])
            delete m_commands[i];
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x1000a190
// SH3CollisionsCommands::Clone
// FUNCTION: SH3COLLISIONS 0x1000a1e0
// SH3CollisionsCommandsClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x1000a230
// ??_GSH3CollisionsCommands
