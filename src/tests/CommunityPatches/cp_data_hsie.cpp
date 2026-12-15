// cp_data_hsie.cpp -- the hsie.ini side of run_cp_data.py: H.sie's hsie.ini (GWX's and OneAlex's copies, read only)
// holds the values hsie.act wrote over the exe's defaults (Val1..Val24, INVENTORY.md hsie.act_ini_loader).  Our exe
// skips hsie.act and takes them from communitypatches.ini, whose GWX defaults (and dist/communitypatches_onealex.ini)
// must be the values of that file.  Each ValN is read with GetPrivateProfileStringA (as hsie.act read it) and parsed
// with the community-patch loader's number parser (CommunityPatches::ParseFloat); then the given communitypatches.ini
// profile is loaded (CommunityPatches::Load, "-" = no file: the GWX defaults of an empty file).
//
// Usage: cp_data_hsie.exe <hsie.ini> <communitypatches.ini | ->
// Output: "Val<n>\t<present>\t<parsed>\t<value>" for n = 1..24, then "<Section>.<Key>=<value>" for every float option.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CommunityPatches.h"

namespace CommunityPatches { void InterfaceStartup() {} }

int main(int argc, char **argv)
{
    using namespace CommunityPatches;
    if (argc < 3)
        return 2;
    char full[MAX_PATH];
    GetFullPathNameA(argv[1], MAX_PATH, full, 0);
    for (int n = 1; n <= 24; n++) {
        char key[8], buf[128], t[128];
        sprintf(key, "Val%d", n);
        GetPrivateProfileStringA("sh3_exe_patches", key, "\x01", buf, sizeof(buf), full);
        bool present = !(buf[0] == 1 && !buf[1]);
        // the loader's own trimming (blanks, a trailing ';' comment): CommunityPatches.cpp Trim
        const char *s = buf;
        while (*s == ' ' || *s == '\t')
            s++;
        int len = (int)strcspn(s, ";");
        while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r'))
            len--;
        memcpy(t, s, len);
        t[len] = 0;
        float v = 0.0f;
        bool ok = present && ParseFloat(t, &v);
        printf("Val%d\t%d\t%d\t%.9g\n", n, present ? 1 : 0, ok ? 1 : 0, v);
    }
    static CommunityPatchOptions o;
    char prof[MAX_PATH];
    if (strcmp(argv[2], "-") == 0)
        SetGwxDefaults(o);
    else {
        GetFullPathNameA(argv[2], MAX_PATH, prof, 0);
        int r = Load(prof, o);
        printf("@load=%d warnings=%d\n", r, WarningCount());
    }
    int count;
    const OptionDesc *d = Options(&count);
    for (int i = 0; i < count; i++)
        if (d[i].type == kFloat)
            printf("%s.%s=%.9g\n", d[i].section, d[i].key, *(const float *)((const char *)&o + d[i].offset));
    return 0;
}
