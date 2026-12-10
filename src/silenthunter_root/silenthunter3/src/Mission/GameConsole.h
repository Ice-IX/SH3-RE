// GameConsole.h -- the "GameConsole" runtime object as its users see it (obtained through
// sVirtual::Message(0x3918b496)): the mission console commands (MisConsole.h) and Page Console.
#ifndef MISSION_GAMECONSOLE_H
#define MISSION_GAMECONSOLE_H

class CConsoleCommand;

// The console's output buffer.
class IConsoleBuffer {
public:
    virtual void _v00() = 0; virtual void _v04() = 0; virtual void _v08() = 0;
    virtual bool IsScrolled() = 0;                                      // +0c the first line is partial
    virtual char* GetText() = 0;                                        // +10
};

class IGameConsole {
public:
    virtual void _v00() = 0;
    virtual IConsoleBuffer* GetBuffer() = 0;                            // +04
    virtual void AddCommand(char* name, CConsoleCommand* cmd) = 0;      // +08
    virtual void RemoveCommand(char* name, CConsoleCommand* cmd) = 0;   // +0c
    virtual void Execute(char* line) = 0;                               // +10
    virtual char* GetLastLine() = 0;                                    // +14
};

#endif
