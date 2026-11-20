// MisConsole.h -- mission commands of the in-game developer console ("GameConsole").
#ifndef MISCONSOLE_H
#define MISCONSOLE_H

#include "MissionBase.h"

// Console output passed to a command (only the print slot is used).
class IConsoleOutput {
public:
    virtual void _v00() = 0;
    virtual void Print(const char* text) = 0;              // +04
};

// The "GameConsole" runtime instance (obtained through sVirtual::Message(0x3918b496)).
class CConsoleCommand;
class IGameConsole {
public:
    virtual void _v00() = 0;
    virtual void _v04() = 0;
    virtual void AddCommand(char* name, CConsoleCommand* cmd) = 0;      // +08
    virtual void RemoveCommand(char* name, CConsoleCommand* cmd) = 0;   // +0c
};

// Command interface (sh3.exe vtable 0x52c5a8).
class CConsoleCommand {
public:
    virtual ~CConsoleCommand() {}
    virtual int Execute(int* argc, char** argv, IConsoleOutput* out) = 0;
    virtual char* GetHelp() { return 0; }
};

// A command registered with the game console under its name (vtable 0x52c5b4).
class CGameConsoleCommand : public CConsoleCommand {
public:
    utl::CString m_name;            // +04
    utl::CString m_help;            // +10
    IGameConsole* m_pConsole;       // +1c

    __forceinline CGameConsoleCommand(IGameConsole* console, char* name, char* help)
    {
        m_name = name;
        m_help = help;
        m_pConsole = console;
        console->AddCommand(m_name.m_pBuf, this);
    }
    virtual ~CGameConsoleCommand()
    {
        if (m_pConsole)
            m_pConsole->RemoveCommand(m_name.m_pBuf, this);
    }
    virtual char* GetHelp();
};

// "showall 1|0": show all mission units on the map (vtable 0x52c5e4).
class CShowAllCmd : public CGameConsoleCommand {
public:
    __forceinline CShowAllCmd(IGameConsole* console)
        : CGameConsoleCommand(console, "showall", "Show all mission units.\n\tUsage:\n\tshowall 1 or 0\n") {}
    virtual int Execute(int* argc, char** argv, IConsoleOutput* out);
};

// "minspawnradius meters" (vtable 0x52c5f0).
class CMinSpawnRadiusCmd : public CGameConsoleCommand {
public:
    __forceinline CMinSpawnRadiusCmd(IGameConsole* console)
        : CGameConsoleCommand(console, "minspawnradius",
                              "Set the minimum spawn radius for the units around the submarine.\n"
                              "\tUsage:\n\tminspawnradius meters\n") {}
    virtual int Execute(int* argc, char** argv, IConsoleOutput* out);
};

// Init object registered with the init manager (vtable 0x52c5d4, global at 0x53d138).
class CMisConsole : public IInit {
public:
    CShowAllCmd* m_pShowAll;            // +04
    CMinSpawnRadiusCmd* m_pMinSpawn;    // +08

    CMisConsole();      // inline, defined in MisConsole.cpp before Shutdown (FITTED, emission order:
    // compiled there, the two inline bodies emit the CMisConsole and IInit vftables, so IInit::vf01
    // 0x4c9a40 lands between CMinSpawnRadiusCmd::Execute and Shutdown as in sh3.exe; in the class
    // they emitted them at the header)
    ~CMisConsole();     // inline, MisConsole.cpp (same)




    virtual bool Init();
    virtual bool Shutdown(int);
};

#endif // MISCONSOLE_H
