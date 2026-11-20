// SimpleCrypt.h - the game-service library's message cipher (SimpleCrypt.cpp, 0x10040960-0x100413e3; vftable
// 0x10054cac; 0x24c bytes: GSLink.h's two ciphers at +0x22B4/+0x2500).  The class name is attested by the error
// texts; the file name and every member name are FITTED (nineteenth pass: the one declaration of the class, used by
// the link, the client, the service and the message packers in place of their SPlayerQueue/CSimpleCrypt views).
#ifndef GS_CLASS_CSIMPLECRYPT
#define GS_CLASS_CSIMPLECRYPT

class CSimpleCrypt
{
public:
    int m_nKey[8];              // +0x04: the positions in the eight key streams
    int m_nSave[8];             // +0x24: saved positions (mode 1)
    int m_nPerm;                // +0x44: the position in s_PermIndex
    int m_n48;                  // +0x48
    char m_Pad[0x200];          // +0x4C (FITTED filler: the cipher's code does not use it)

    CSimpleCrypt();                                         // 0x10041100
    virtual ~CSimpleCrypt();                                // 0x10040960
    void Reset();                                           // 0x10040970
    void Mix(char *p, int size);
    void Unmix(char *p, int size);
    void Scramble(char *p, int size);
    void Unscramble(char *p, int size);
    void XorA(char *p);
    void XorB(char *p);
    void XorA(char *p, int size);
    void XorAB(char *p, int size);
    void Encrypt(char *p, int size, int mode);              // 0x10041290
    void Decrypt(char *p, int size, int mode);              // 0x10041320
    static void Permute(int pos);
    static void InitScrambleMatrix();
    static void Init();                                     // 0x100413b0
};

#endif
