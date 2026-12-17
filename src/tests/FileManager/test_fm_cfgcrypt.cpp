// Unit test for CCfgCrypt (FileManager/CfgCrypt.cpp, FileManager.dll 0x10002720-0x10002b4f,
// FM-A): table consistency, key-stream periods, and the encode/decode round trips of the
// char, string and vector forms (the forms the ini files use).
#define FILEMANAGER_EXPORTS
#define FM_USE_CFGCRYPT
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define FAIL() (fails++, printf("  %s(%d): check failed\n", __FILE__, __LINE__))

extern "C" void *fake_unused = 0;
static void FakeFree(void *p) { free(p); }
extern "C" void *fake_EngFree = (void *)&FakeFree;

// exposes the protected key streams and tables
struct CTestCrypt : public CCfgCrypt
{
    unsigned char B1() { return GetB1(); }
    unsigned char B2() { return GetB2(); }
    unsigned char B3() { return GetB3(); }
    static unsigned char AE(int i) { return m_acAE[i]; }
    static unsigned char AD(int i) { return m_acAD[i]; }
    static unsigned char XS(int i) { return m_acXS[i]; }
};

int test_fm_cfgcrypt()
{
    int fails = 0;
    int i;

    // the decode table is the inverse permutation of the encode table
    for (i = 0; i < 256; i++)
        if (CTestCrypt::AD(CTestCrypt::AE(i)) != i)
            FAIL();
    if (CTestCrypt::AE(0) != 0)     // so that EncodeString keeps the terminator semantics
        FAIL();

    // key streams have periods 29, 39 and 41
    CTestCrypt c;
    if (c.m_nPosV1 || c.m_nPosV2 || c.m_nPosV3 || c.m_cLast)
        FAIL();
    unsigned char s1[29], s2[39], s3[41];
    for (i = 0; i < 29; i++) s1[i] = c.B1();
    for (i = 0; i < 39; i++) s2[i] = c.B2();
    for (i = 0; i < 41; i++) s3[i] = c.B3();
    if (c.m_nPosV1 || c.m_nPosV2 || c.m_nPosV3)
        FAIL();
    for (i = 0; i < 29; i++) if (c.B1() != s1[i]) FAIL();
    for (i = 0; i < 39; i++) if (c.B2() != s2[i]) FAIL();
    for (i = 0; i < 41; i++) if (c.B3() != s3[i]) FAIL();

    // Xor13 is an involution for the same key position
    {
        CCfgCrypt a, b;
        char x = 'Q';
        a.Xor13(x);
        if (x == 'Q') FAIL();
        b.Xor13(x);
        if (x != 'Q') FAIL();
    }

    // EncodeChar/DecodeChar stream round trip (2000 bytes: wraps every key stream)
    {
        CCfgCrypt enc, dec;
        enc.SetLastChar(0x5a);
        dec.SetLastChar(0x5a);
        for (i = 0; i < 2000; i++) {
            char p = (char)(i * 7 + 3), x = p;
            enc.EncodeChar(x);
            dec.DecodeChar(x);
            if (x != p) { FAIL(); break; }
        }
    }

    // EncodeVector == EncodeChar applied byte by byte; DecodeVector inverts it
    {
        char buf[300], ref[300], org[300];
        for (i = 0; i < 300; i++) org[i] = buf[i] = ref[i] = (char)(i ^ 0x3c);
        CCfgCrypt v, s, d;
        v.EncodeVector(buf, 300);
        for (i = 0; i < 300; i++) s.EncodeChar(ref[i]);
        if (memcmp(buf, ref, 300)) FAIL();
        if (!memcmp(buf, org, 300)) FAIL();
        d.DecodeVector(buf, 300);
        if (memcmp(buf, org, 300)) FAIL();
        // ResetData restarts the streams
        v.ResetData();
        memcpy(buf, org, 300);
        v.EncodeVector(buf, 300);
        if (memcmp(buf, ref, 300)) FAIL();
    }

    // strings: no 0 byte is ever produced, and decoding restores the text
    {
        CCfgCrypt k;
        char str[400];
        for (i = 0; i < 399; i++) str[i] = (char)(1 + (i * 13) % 255);
        str[399] = 0;
        char org[400];
        memcpy(org, str, 400);
        k.EncodeString(str);
        if ((int)strlen(str) != 399) FAIL();
        if (!memcmp(str, org, 400)) FAIL();
        k.DecodeString(str);
        if (memcmp(str, org, 400)) FAIL();
        strcpy(str, "Section");
        k.EncodeString(str);
        k.DecodeString(str);
        if (strcmp(str, "Section")) FAIL();
    }

    // CharCombineE/D chain on the previous cipher byte
    {
        CCfgCrypt e, d;
        char a = 0x11, b = 0x22;
        e.CharCombineE(a);                 // a ^= 0, last = a
        e.CharCombineE(b);                 // b ^= a
        if (a != 0x11 || b != (0x22 ^ 0x11)) FAIL();
        d.CharCombineD(a);
        d.CharCombineD(b);
        if (a != 0x11 || b != 0x22) FAIL();
    }
    return fails;
}
