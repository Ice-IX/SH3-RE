// SimpleCrypt.cpp - the game-service library's message cipher (Multiplayer.act, 0x10040960-0x100413e3, between
// ClientPlayerList.cpp and GSTrace.cpp; vftable 0x10054cac).  The class name and InitScrambleMatrix are attested
// by the error texts; the file name and every other name are FITTED.  A message is mixed (a running xor plus a
// nibble rotation), scrambled in 8-byte blocks by one of 0x4f1 permutations of eight positions and xored with two
// sets of four key streams (key lengths 37..55).  Mode 1 uses only the first key set from a saved position (the
// cipher state is left as it was).  The permutation table is built once (Init: 0x100413b0).  No /GS
// (docs/multiplayer.md).  The class is declared in SimpleCrypt.h (nineteenth pass).
#include <string.h>
#include "GameService.h"

void GSLog(const char *fmt, ...);                           // 0x10041430 (GSTrace.cpp)
extern "C" __declspec(dllimport) int __cdecl rand();
extern "C" __declspec(dllimport) void __cdecl srand(unsigned int seed);
extern "C" __declspec(dllimport) long __cdecl time(long *t);

#define GS_PERMS    0x4f1

// CSimpleCrypt: SimpleCrypt.h (nineteenth pass; through GameService.h)

// 0x10053760
static const unsigned char s_KeyA[37] = {
    0xf7, 0xa9, 0x66, 0x11, 0xe1, 0x10, 0xec, 0xc6, 0x7b, 0x67, 0x6a, 0xd4, 0x4b, 0x67, 0x38, 0xda,
    0x98, 0x38, 0xec, 0x3a, 0x95, 0x82, 0xdd, 0x5a, 0xea, 0x86, 0x28, 0x53, 0xd8, 0x02, 0x1e, 0x67,
    0x24, 0x4f, 0xb9, 0xf7, 0x6e,
};
// 0x10053788
static const unsigned char s_KeyB[41] = {
    0x9b, 0x48, 0xe9, 0xd2, 0xe4, 0xf9, 0x86, 0x60, 0xb0, 0x95, 0x13, 0x67, 0x9d, 0x3e, 0x70, 0x8e,
    0xd2, 0x77, 0xc3, 0xf8, 0x2e, 0x2a, 0x8d, 0x61, 0x57, 0x69, 0xf3, 0xb9, 0xc8, 0x4f, 0x30, 0xa0,
    0x52, 0xc9, 0x84, 0x16, 0x2d, 0xce, 0xc3, 0x2f, 0x99,
};
// 0x100537b4
static const unsigned char s_KeyC[47] = {
    0xf1, 0xb2, 0xcd, 0x0e, 0x16, 0xa8, 0x5f, 0x2c, 0xc7, 0xf2, 0x15, 0x69, 0x17, 0x09, 0xc2, 0x20,
    0xa1, 0x82, 0xc3, 0x8f, 0x3b, 0x56, 0x46, 0x54, 0x2f, 0xfb, 0x3d, 0xd0, 0x58, 0x94, 0xe2, 0xea,
    0x5c, 0xcd, 0x80, 0xc7, 0xef, 0x9e, 0x3b, 0x91, 0xc4, 0xbb, 0xbc, 0x3b, 0xae, 0xc6, 0x01,
};
// 0x100537e4
static const unsigned char s_KeyD[53] = {
    0xeb, 0xa5, 0x39, 0xbb, 0x84, 0x30, 0x97, 0xa4, 0xdb, 0x19, 0xd6, 0xbb, 0xaa, 0x2b, 0xdd, 0x64,
    0xb5, 0x47, 0xf1, 0x90, 0xa8, 0xf9, 0xa5, 0xc2, 0x79, 0x51, 0xde, 0x59, 0xdb, 0xf8, 0x2e, 0xaa,
    0x16, 0x6c, 0x76, 0x14, 0xda, 0xba, 0xfb, 0x9e, 0x20, 0xc9, 0x64, 0x67, 0x95, 0xd5, 0xef, 0xe9,
    0x15, 0xe4, 0x3d, 0x9d, 0xaf,
};
// 0x1005381c
static const unsigned char s_KeyE[43] = {
    0x74, 0xd0, 0xd7, 0x3b, 0xc5, 0x2d, 0xfa, 0xb2, 0x19, 0xfc, 0x4a, 0x77, 0xfb, 0xe8, 0x53, 0x20,
    0x35, 0x1d, 0xab, 0x73, 0x99, 0x9f, 0x61, 0x2e, 0x58, 0x25, 0x15, 0x1c, 0x10, 0x00, 0x62, 0x72,
    0x9a, 0x46, 0xca, 0x45, 0x64, 0xe3, 0xc5, 0xa0, 0x59, 0xce, 0xa4,
};
// 0x10053848
static const unsigned char s_KeyF[49] = {
    0x52, 0x7a, 0x88, 0x4b, 0x39, 0x64, 0xb2, 0x54, 0x61, 0x19, 0x24, 0x5f, 0x9b, 0xbe, 0x6b, 0x6e,
    0xc6, 0xb8, 0x10, 0xa7, 0xd7, 0xaa, 0x22, 0xbc, 0xd3, 0xea, 0xf9, 0x3e, 0x52, 0x5d, 0xc9, 0x17,
    0x11, 0xcf, 0x20, 0x56, 0x4c, 0xe6, 0x53, 0xd4, 0x0b, 0xd7, 0xb2, 0x76, 0x63, 0x1e, 0xf3, 0x86,
    0x91,
};
// 0x1005387c
static const unsigned char s_KeyG[51] = {
    0x4d, 0x7f, 0xdb, 0x4c, 0xc8, 0x62, 0x82, 0x7b, 0xa1, 0x1f, 0xbb, 0x82, 0x91, 0x78, 0x42, 0x0d,
    0x3c, 0xf6, 0x45, 0x65, 0xfa, 0x32, 0x10, 0xe7, 0x93, 0xd0, 0x4c, 0xed, 0x38, 0x0c, 0x3b, 0xa1,
    0x42, 0x9d, 0x19, 0xba, 0x60, 0x1c, 0xd9, 0x64, 0x7a, 0x83, 0x10, 0x41, 0x3f, 0xd5, 0x1e, 0x6a,
    0xb4, 0xf8, 0x31,
};
// 0x100538b0
static const unsigned char s_KeyH[55] = {
    0x53, 0x7c, 0xc9, 0x16, 0x6c, 0xb3, 0x8a, 0xe1, 0x1e, 0xa7, 0x02, 0x6f, 0xde, 0xe0, 0x0d, 0xc6,
    0x50, 0x2d, 0x13, 0xb5, 0x37, 0x0a, 0x42, 0x0a, 0x48, 0x90, 0xf6, 0xb2, 0x2a, 0xd2, 0x07, 0x23,
    0x3b, 0xa3, 0x05, 0xef, 0x09, 0xd5, 0x6d, 0x53, 0x33, 0x92, 0xda, 0x31, 0xfc, 0xa0, 0xb0, 0x53,
    0x29, 0x46, 0x8c, 0x5b, 0xf3, 0x21, 0x23,
};
// 0x100538e8
static const int s_PermIndex[0x4f1] = {
    897, 370, 150, 279, 714, 1127, 974, 122, 343, 497, 791, 597, 661, 706, 774, 614,
    871, 632, 997, 265, 2, 909, 880, 439, 993, 146, 433, 622, 270, 253, 996, 1134,
    330, 649, 3, 134, 1073, 308, 334, 644, 960, 268, 1048, 1148, 741, 1188, 123, 539,
    414, 1100, 805, 574, 1260, 640, 138, 48, 536, 668, 18, 1240, 575, 1007, 333, 184,
    328, 1196, 1085, 657, 422, 694, 1181, 638, 238, 531, 563, 801, 765, 319, 290, 485,
    1177, 1186, 473, 428, 1023, 352, 382, 409, 381, 1020, 696, 1098, 1027, 511, 1212, 1176,
    1012, 730, 1157, 103, 709, 206, 472, 946, 72, 899, 717, 256, 427, 608, 186, 937,
    888, 1112, 314, 854, 641, 735, 744, 538, 412, 598, 162, 1234, 389, 430, 276, 164,
    126, 782, 565, 464, 371, 149, 855, 83, 522, 10, 488, 623, 1153, 438, 711, 29,
    483, 116, 506, 193, 8, 189, 797, 754, 881, 12, 1142, 397, 515, 890, 136, 283,
    859, 228, 1159, 666, 528, 466, 968, 1163, 1114, 630, 839, 652, 693, 1044, 1087, 305,
    92, 549, 800, 679, 296, 375, 836, 460, 76, 387, 46, 710, 1175, 943, 976, 310,
    351, 823, 904, 289, 529, 177, 272, 995, 339, 360, 1068, 165, 393, 535, 491, 317,
    418, 119, 552, 482, 933, 818, 385, 60, 1198, 205, 618, 1210, 545, 970, 973, 821,
    1059, 6, 1105, 151, 984, 743, 929, 588, 760, 291, 915, 54, 91, 96, 232, 1055,
    1047, 1236, 752, 983, 810, 405, 1201, 244, 367, 1008, 468, 734, 873, 825, 380, 889,
    243, 376, 70, 490, 660, 784, 988, 863, 1099, 445, 403, 612, 1206, 1117, 15, 898,
    749, 34, 230, 963, 1132, 229, 349, 739, 105, 948, 720, 104, 98, 1037, 584, 627,
    1093, 131, 1162, 475, 1173, 958, 816, 192, 86, 261, 783, 604, 30, 1180, 493, 40,
    978, 130, 1058, 989, 691, 356, 87, 530, 1226, 406, 496, 1108, 234, 248, 62, 576,
    303, 716, 876, 355, 762, 753, 939, 504, 1253, 448, 577, 555, 1221, 1191, 1225, 845,
    156, 593, 601, 78, 450, 775, 1217, 346, 736, 872, 1161, 492, 755, 615, 1222, 697,
    477, 82, 793, 596, 1096, 665, 329, 1053, 114, 804, 786, 857, 1244, 789, 938, 425,
    554, 1091, 695, 378, 431, 64, 851, 1151, 501, 537, 607, 219, 969, 721, 446, 160,
    426, 532, 1042, 853, 790, 498, 603, 796, 295, 944, 1066, 682, 31, 692, 65, 737,
    699, 236, 624, 9, 1168, 813, 590, 972, 313, 307, 509, 211, 1102, 815, 474, 1024,
    1022, 400, 410, 896, 336, 962, 847, 43, 811, 633, 647, 838, 1200, 318, 1195, 1034,
    1125, 865, 1182, 505, 1038, 420, 163, 80, 118, 1072, 703, 388, 183, 708, 1166, 421,
    1050, 740, 812, 155, 704, 1136, 886, 1141, 1239, 670, 925, 502, 928, 548, 148, 467,
    67, 947, 379, 982, 113, 383, 940, 731, 1040, 120, 643, 245, 945, 676, 364, 1079,
    728, 63, 1215, 1131, 74, 111, 852, 50, 368, 17, 671, 454, 930, 954, 674, 108,
    1160, 877, 1021, 817, 52, 503, 214, 327, 512, 1193, 712, 195, 1000, 481, 223, 1084,
    1178, 726, 226, 260, 1207, 653, 1255, 106, 458, 1106, 1019, 1033, 942, 377, 672, 558,
    452, 826, 325, 1183, 592, 788, 69, 1041, 636, 191, 21, 840, 628, 715, 337, 1139,
    658, 1219, 49, 1003, 841, 589, 1230, 616, 610, 926, 300, 321, 302, 79, 1179, 42,
    934, 1076, 231, 471, 216, 856, 38, 1032, 524, 806, 102, 1251, 747, 927, 125, 835,
    470, 550, 521, 239, 525, 803, 507, 5, 761, 88, 396, 432, 453, 587, 157, 991,
    689, 1194, 1094, 912, 950, 93, 795, 809, 323, 1056, 1229, 861, 1256, 224, 757, 770,
    1061, 510, 68, 187, 513, 447, 259, 451, 1009, 681, 1074, 215, 829, 408, 639, 23,
    914, 213, 1156, 152, 424, 698, 100, 25, 263, 1203, 1104, 1030, 578, 1081, 987, 792,
    1152, 520, 109, 1017, 773, 188, 142, 566, 399, 723, 1075, 0, 1202, 771, 887, 1158,
    559, 140, 820, 547, 324, 667, 1262, 594, 620, 271, 833, 84, 1015, 395, 1086, 267,
    878, 1016, 688, 35, 390, 824, 518, 344, 1214, 181, 258, 461, 169, 99, 1011, 781,
    198, 1064, 1249, 595, 32, 799, 285, 298, 174, 602, 1209, 769, 413, 582, 527, 526,
    662, 404, 348, 725, 864, 957, 919, 543, 331, 1258, 573, 499, 1097, 905, 952, 391,
    407, 429, 220, 77, 766, 335, 600, 941, 1052, 172, 1165, 85, 951, 673, 117, 463,
    1121, 772, 685, 175, 561, 1248, 571, 66, 634, 1123, 1155, 830, 280, 642, 304, 1109,
    210, 686, 306, 713, 722, 24, 908, 885, 514, 551, 273, 832, 1005, 353, 508, 1026,
    868, 1025, 1169, 154, 1122, 870, 1250, 1013, 444, 347, 756, 848, 961, 1067, 650, 1241,
    923, 132, 158, 707, 441, 201, 748, 200, 250, 648, 967, 875, 1261, 1192, 869, 583,
    758, 225, 326, 1197, 1218, 814, 1119, 194, 322, 808, 4, 242, 202, 1154, 1036, 907,
    1189, 1167, 900, 171, 384, 167, 284, 1190, 51, 1224, 486, 780, 1208, 47, 874, 971,
    423, 90, 903, 846, 121, 1078, 1254, 733, 1144, 654, 373, 850, 144, 252, 1257, 519,
    358, 249, 562, 275, 61, 1263, 309, 1095, 611, 419, 516, 727, 217, 56, 478, 893,
    197, 544, 190, 964, 585, 828, 953, 11, 436, 1120, 557, 981, 955, 931, 724, 959,
    16, 683, 910, 1252, 606, 1140, 975, 1138, 687, 255, 440, 480, 278, 1063, 867, 342,
    484, 767, 1069, 185, 705, 542, 637, 288, 241, 487, 1103, 1006, 95, 1145, 1051, 1,
    998, 292, 879, 208, 949, 591, 883, 746, 1070, 449, 45, 294, 266, 19, 1184, 411,
    901, 129, 286, 361, 1237, 282, 759, 27, 402, 293, 251, 1228, 580, 572, 1129, 233,
    340, 990, 932, 1039, 866, 33, 1014, 1083, 702, 180, 246, 254, 659, 621, 894, 918,
    819, 533, 1147, 372, 956, 834, 159, 1088, 182, 913, 36, 176, 94, 1135, 684, 1111,
    281, 107, 20, 416, 860, 81, 363, 779, 1126, 1172, 884, 1205, 569, 794, 1115, 354,
    227, 1004, 678, 902, 738, 168, 39, 417, 1213, 287, 798, 922, 776, 476, 257, 777,
    1146, 311, 1235, 124, 844, 203, 1028, 911, 1080, 1118, 166, 1046, 479, 586, 135, 1223,
    394, 631, 362, 1060, 935, 274, 646, 262, 141, 1043, 977, 204, 73, 768, 173, 1130,
    1137, 560, 71, 1128, 651, 137, 701, 57, 680, 849, 14, 455, 1216, 222, 895, 619,
    605, 581, 359, 332, 567, 1231, 570, 443, 785, 1057, 139, 301, 822, 1247, 675, 128,
    22, 917, 297, 247, 556, 999, 1101, 1245, 732, 357, 663, 41, 1077, 55, 28, 218,
    1031, 1204, 1149, 700, 617, 1246, 494, 921, 1092, 338, 916, 44, 1090, 58, 751, 26,
    178, 127, 613, 143, 540, 1170, 979, 986, 750, 489, 53, 59, 626, 457, 179, 609,
    350, 1124, 778, 541, 906, 564, 1071, 1185, 37, 787, 365, 579, 341, 745, 240, 807,
    1164, 374, 133, 568, 209, 170, 469, 199, 401, 1227, 1150, 994, 719, 664, 315, 147,
    1110, 831, 1187, 1002, 1243, 369, 1062, 1259, 299, 882, 212, 1029, 1116, 965, 459, 1232,
    1107, 392, 858, 837, 920, 7, 1171, 924, 980, 1065, 1199, 1174, 435, 1049, 690, 320,
    415, 625, 517, 442, 656, 75, 802, 437, 112, 221, 645, 534, 718, 763, 110, 161,
    1211, 434, 1054, 386, 842, 345, 1045, 629, 523, 207, 1133, 101, 456, 1220, 742, 235,
    115, 546, 1035, 1238, 985, 843, 1089, 669, 500, 277, 145, 312, 655, 892, 269, 1242,
    764, 891, 1264, 827, 1082, 966, 462, 89, 635, 992, 1018, 1143, 153, 495, 553, 1010,
    13, 1233, 677, 1001, 316, 366, 465, 862, 264, 1113, 196, 237, 97, 599, 936, 398,
    729,
};

static int s_nPerms = 0;                  // 0x10069888
static int s_Perm[8] = {0};                 // 0x1006988c
static bool s_bUsed[8] = {0};               // 0x100698ac
static unsigned char s_Matrix[GS_PERMS][8] = {0};   // 0x100698b8
int g_nGSSeed = 0;                        // 0x1006c040
bool g_bGSCryptInit = 0;                  // 0x1006c044

// FUNCTION: MULTIPLAYER 0x10040960
CSimpleCrypt::~CSimpleCrypt()
{
}

// FUNCTION: MULTIPLAYER 0x10040970
void CSimpleCrypt::Reset()
{
    for (int i = 0; i < 8; i++)
        m_nKey[i] = 0;
    for (int j = 0; j < 8; j++)
        m_nSave[j] = 0;
    m_nPerm = 0;
    m_n48 = 0;
}

// FUNCTION: MULTIPLAYER 0x100409b0
void CSimpleCrypt::Mix(char *p, int size)
{
    int i;
    for (i = 1; i < size; i++)
        p[i] ^= p[i - 1];
    char lo = p[size - 1] & 0xf;
    for (i = size - 1; i > 0; i--)
        p[i] = (p[i] & 0xf0) | (p[i - 1] & 0xf);
    p[0] = (p[0] & 0xf0) | lo;
}

// FUNCTION: MULTIPLAYER 0x10040a10
void CSimpleCrypt::Unmix(char *p, int size)
{
    int i;
    char lo = p[0] & 0xf;
    for (i = 0; i < size - 1; i++)
        p[i] = (p[i] & 0xf0) | (p[i + 1] & 0xf);
    p[size - 1] = (p[size - 1] & 0xf0) | lo;
    for (i = size - 1; i > 0; i--)
        p[i] ^= p[i - 1];
}

// FITTED: `left` defined per block as size - i (stored after the entry test) and the short block copied by a byte
// loop (cl makes it the guarded rep movs; memcpy changed the whole block's scheduling).
// FUNCTION: MULTIPLAYER 0x10040a70
void CSimpleCrypt::Scramble(char *p, int size)
{
    for (int i = 0; i < size; i += 8) {
        int left = size - i;
        int k = s_PermIndex[m_nPerm++];
        if (m_nPerm < 0 || m_nPerm > GS_PERMS - 1)
            m_nPerm = 0;
        if (k < 0 || k > GS_PERMS - 1)
            k = 0;
        char tmp[8];
        if (left >= 8) {
            int j;
            for (j = 0; j < 8; j++)
                tmp[j] = p[i + j];
            for (j = 0; j < 8; j++)
                p[i + s_Matrix[k][j]] = tmp[j];
        } else {
            int j;
            for (j = 0; j < left; j++)
                tmp[j] = p[i + j];
            int n = 0;
            for (j = 0; j < 8; j++)
                if (s_Matrix[k][j] < left)
                    p[i + s_Matrix[k][j]] = tmp[n++];
        }
    }
}

// FITTED: as Scramble.
// FUNCTION: MULTIPLAYER 0x10040c90
void CSimpleCrypt::Unscramble(char *p, int size)
{
    for (int i = 0; i < size; i += 8) {
        int left = size - i;
        int k = s_PermIndex[m_nPerm++];
        if (m_nPerm < 0 || m_nPerm > GS_PERMS - 1)
            m_nPerm = 0;
        if (k < 0 || k > GS_PERMS - 1)
            k = 0;
        char tmp[8];
        if (left >= 8) {
            int j;
            for (j = 0; j < 8; j++)
                tmp[j] = p[i + j];
            for (j = 0; j < 8; j++)
                p[i + j] = tmp[s_Matrix[k][j]];
        } else {
            int j;
            for (j = 0; j < left; j++)
                tmp[j] = p[i + j];
            int n = 0;
            for (j = 0; j < 8; j++)
                if (s_Matrix[k][j] < left)
                    p[i + n++] = tmp[s_Matrix[k][j]];
        }
    }
}

// FUNCTION: MULTIPLAYER 0x10040eb0
unsigned short GSRandom()
{
    return (unsigned short)(g_nGSSeed = rand() ^ (unsigned char)g_nGSSeed << 8);
}

// FUNCTION: MULTIPLAYER 0x10040ed0
unsigned short GSChecksum(char *p, int size)
{
    int n = size >> 1;
    int sum = 0;
    for (int i = 0; i < n; i++)
        sum += ((unsigned short *)p)[i];
    if (n * 2 != size)
        sum += (unsigned char)p[size - 1];
    return (unsigned short)sum;
}

// FUNCTION: MULTIPLAYER 0x10040f10
void CSimpleCrypt::Permute(int pos)
{
    for (int i = 0; i < 8; i++) {
        int d = (pos - i) & 7;
        if (d == 0 || d == 1 || d == 7)
            continue;
        if (s_bUsed[i])
            continue;
        s_bUsed[i] = true;
        s_Perm[pos] = i;
        if (pos == 7) {
            for (int j = 0; j < 8; j++)
                s_Matrix[s_nPerms][j] = (unsigned char)s_Perm[j];
            s_nPerms++;
        } else
            Permute(pos + 1);
        s_bUsed[i] = false;
    }
}

// FUNCTION: MULTIPLAYER 0x10041000
void CSimpleCrypt::XorA(char *p)
{
    unsigned char a = s_KeyA[m_nKey[0]++];
    if (m_nKey[0] >= (int)sizeof(s_KeyA))
        m_nKey[0] = 0;
    unsigned char b = s_KeyB[m_nKey[1]++];
    if (m_nKey[1] >= (int)sizeof(s_KeyB))
        m_nKey[1] = 0;
    unsigned char c = s_KeyC[m_nKey[2]++];
    if (m_nKey[2] >= (int)sizeof(s_KeyC))
        m_nKey[2] = 0;
    unsigned char d = s_KeyD[m_nKey[3]++];
    if (m_nKey[3] >= (int)sizeof(s_KeyD))
        m_nKey[3] = 0;
    *p ^= d ^ c ^ b ^ a;
}

// FUNCTION: MULTIPLAYER 0x10041080
void CSimpleCrypt::XorB(char *p)
{
    unsigned char a = s_KeyE[m_nKey[4]++];
    if (m_nKey[4] >= (int)sizeof(s_KeyE))
        m_nKey[4] = 0;
    unsigned char b = s_KeyF[m_nKey[5]++];
    if (m_nKey[5] >= (int)sizeof(s_KeyF))
        m_nKey[5] = 0;
    unsigned char c = s_KeyG[m_nKey[6]++];
    if (m_nKey[6] >= (int)sizeof(s_KeyG))
        m_nKey[6] = 0;
    unsigned char d = s_KeyH[m_nKey[7]++];
    if (m_nKey[7] >= (int)sizeof(s_KeyH))
        m_nKey[7] = 0;
    *p ^= d ^ c ^ b ^ a;
}

// FUNCTION: MULTIPLAYER 0x10041100
CSimpleCrypt::CSimpleCrypt()
{
    Reset();
}

// FUNCTION: MULTIPLAYER 0x10041170
void CSimpleCrypt::XorA(char *p, int size)
{
    for (int i = 0; i < size; i++)
        XorA(p + i);
}

// FUNCTION: MULTIPLAYER 0x100411a0
void CSimpleCrypt::XorAB(char *p, int size)
{
    for (int i = 0; i < size; i++) {
        XorA(p + i);
        XorB(p + i);
    }
}

// FUNCTION: MULTIPLAYER 0x100411d0
void CSimpleCrypt::InitScrambleMatrix()
{
    char seen[GS_PERMS];
    memset(seen, 0, sizeof(seen));
    for (int i = 0; i < GS_PERMS; i++) {
        int k = s_PermIndex[i];
        if (k < 0 || k > GS_PERMS - 1)
            GSLog("Error: CSimpleCrypt::InitScrambleMatrix() Perm index out of range\n");
        if (seen[k])
            GSLog("CSimpleCrypt::InitScrambleMatrix() Perm index duplicate\n");
        seen[k] = 1;
    }
    GSLog("Permutation matrix OK\n");
    memset(s_Perm, 0, sizeof(s_Perm));
    memset(s_bUsed, 0, sizeof(s_bUsed));
    s_nPerms = 0;
    Permute(0);
}

// FUNCTION: MULTIPLAYER 0x10041290
void CSimpleCrypt::Encrypt(char *p, int size, int mode)
{
    switch (mode) {
    case 0:
        Mix(p, size);
        Scramble(p, size);
        XorAB(p, size);
        break;
    case 1:
        m_nSave[0] = m_nKey[0];
        m_nSave[1] = m_nKey[1];
        m_nSave[2] = m_nKey[2];
        m_nSave[3] = m_nKey[3];
        Mix(p, size);
        XorA(p, size);
        m_nKey[0] = m_nSave[0];
        m_nKey[1] = m_nSave[1];
        m_nKey[2] = m_nSave[2];
        m_nKey[3] = m_nSave[3];
        break;
    }
}

// FUNCTION: MULTIPLAYER 0x10041320
void CSimpleCrypt::Decrypt(char *p, int size, int mode)
{
    switch (mode) {
    case 0:
        XorAB(p, size);
        Unscramble(p, size);
        Unmix(p, size);
        break;
    case 1:
        m_nSave[0] = m_nKey[0];
        m_nSave[1] = m_nKey[1];
        m_nSave[2] = m_nKey[2];
        m_nSave[3] = m_nKey[3];
        XorA(p, size);
        Unmix(p, size);
        m_nKey[0] = m_nSave[0];
        m_nKey[1] = m_nSave[1];
        m_nKey[2] = m_nSave[2];
        m_nKey[3] = m_nSave[3];
        break;
    }
}

// FUNCTION: MULTIPLAYER 0x100413b0
void CSimpleCrypt::Init()
{
    srand(time(0));
    g_nGSSeed = rand();
    if (!g_bGSCryptInit)
        InitScrambleMatrix();
    g_bGSCryptInit = true;
}

// FUNCTION: MULTIPLAYER 0x10041150
// ??_GCSimpleCrypt
