/* Wave.c - the RIFF/WAVE reader the wave sound files of SoundFile.cpp (CWaveFile) use: the DirectX SDK
 * sample wave library's reading half (WaveOpenFile, WaveStartDataRead, WaveReadFile, WaveCloseReadFile;
 * mmio), compiled with the game's compiler as C after SysMain.cpp (0x10008ef0-0x100091f0).  Rewritten for
 * this project from the original's code (decision Q10 b; docs/dll-rebuild/P11.md); the TU name and the
 * local names are FITTED.  The sample's writing half (WaveCreateFile ...) is not referenced (the
 * Placeholder.cpp phantoms mmioWrite / mmioCreateChunk stand for it).
 * Original bug kept: WaveReadFile returns 1, not mmioGetInfo's error code, when mmioGetInfo fails
 * (`nError = mmioGetInfo(...) != 0`). */
#include <windows.h>
#include <mmsystem.h>
#include <string.h>

#define WAVE_ER_MEM             0xe000
#define WAVE_ER_CANNOTOPEN      0xe100
#define WAVE_ER_NOTWAVEFILE     0xe101
#define WAVE_ER_CANNOTREAD      0xe102
#define WAVE_ER_CORRUPTWAVEFILE 0xe103

/* Opens a wave file for reading: the RIFF chunk (out), the format (allocated, out) */
// FUNCTION: SOUND 0x10008ef0
int WaveOpenFile(char *pszFileName, HMMIO *phmmioIn, WAVEFORMATEX **ppwfxInfo, MMCKINFO *pckInRIFF)
{
    HMMIO hmmioIn;
    MMCKINFO ckIn;
    PCMWAVEFORMAT pcmWaveFormat;
    WORD cbExtraAlloc;
    int nError;

    *ppwfxInfo = NULL;
    nError = 0;
    hmmioIn = NULL;

    if ((hmmioIn = mmioOpen(pszFileName, NULL, MMIO_ALLOCBUF | MMIO_READ)) == NULL) {
        nError = WAVE_ER_CANNOTOPEN;
        goto ERROR_READING_WAVE;
    }
    if ((nError = (int)mmioDescend(hmmioIn, pckInRIFF, NULL, 0)) != 0)
        goto ERROR_READING_WAVE;
    if (pckInRIFF->ckid != FOURCC_RIFF || pckInRIFF->fccType != mmioFOURCC('W', 'A', 'V', 'E')) {
        nError = WAVE_ER_NOTWAVEFILE;
        goto ERROR_READING_WAVE;
    }
    ckIn.ckid = mmioFOURCC('f', 'm', 't', ' ');
    if ((nError = (int)mmioDescend(hmmioIn, &ckIn, pckInRIFF, MMIO_FINDCHUNK)) != 0)
        goto ERROR_READING_WAVE;
    if (ckIn.cksize < (long)sizeof(PCMWAVEFORMAT)) {
        nError = WAVE_ER_NOTWAVEFILE;
        goto ERROR_READING_WAVE;
    }
    if (mmioRead(hmmioIn, (HPSTR)&pcmWaveFormat, (long)sizeof(pcmWaveFormat)) != (long)sizeof(pcmWaveFormat)) {
        nError = WAVE_ER_CANNOTREAD;
        goto ERROR_READING_WAVE;
    }
    if (pcmWaveFormat.wf.wFormatTag == WAVE_FORMAT_PCM)
        cbExtraAlloc = 0;
    else if (mmioRead(hmmioIn, (HPSTR)&cbExtraAlloc, (long)sizeof(cbExtraAlloc)) != (long)sizeof(cbExtraAlloc)) {
        nError = WAVE_ER_CANNOTREAD;
        goto ERROR_READING_WAVE;
    }
    if ((*ppwfxInfo = (WAVEFORMATEX *)GlobalAlloc(GMEM_FIXED, sizeof(WAVEFORMATEX) + cbExtraAlloc)) == NULL) {
        nError = WAVE_ER_MEM;
        goto ERROR_READING_WAVE;
    }
    memcpy(*ppwfxInfo, &pcmWaveFormat, sizeof(pcmWaveFormat));
    (*ppwfxInfo)->cbSize = cbExtraAlloc;
    if (cbExtraAlloc != 0) {
        if (mmioRead(hmmioIn, (HPSTR)(((BYTE *)&((*ppwfxInfo)->cbSize)) + sizeof(cbExtraAlloc)),
                     (long)cbExtraAlloc) != (long)cbExtraAlloc) {
            nError = WAVE_ER_NOTWAVEFILE;
            goto ERROR_READING_WAVE;
        }
    }
    if ((nError = mmioAscend(hmmioIn, &ckIn, 0)) != 0)
        goto ERROR_READING_WAVE;
    goto TEMPCLEANUP;

ERROR_READING_WAVE:
    if (*ppwfxInfo != NULL) {
        GlobalFree(*ppwfxInfo);
        *ppwfxInfo = NULL;
    }
    if (hmmioIn != NULL) {
        mmioClose(hmmioIn, 0);
        hmmioIn = NULL;
    }
TEMPCLEANUP:
    *phmmioIn = hmmioIn;
    return nError;
}

/* Positions the reader at the 'data' chunk (call before WaveReadFile) */
// FUNCTION: SOUND 0x100090a0
int WaveStartDataRead(HMMIO *phmmioIn, MMCKINFO *pckIn, MMCKINFO *pckInRIFF)
{
    int nError;

    mmioSeek(*phmmioIn, pckInRIFF->dwDataOffset + sizeof(FOURCC), SEEK_SET);
    pckIn->ckid = mmioFOURCC('d', 'a', 't', 'a');
    nError = mmioDescend(*phmmioIn, pckIn, pckInRIFF, MMIO_FINDCHUNK);
    return nError;
}

/* Reads up to cbRead bytes of the data chunk (pckIn->cksize counts down) */
// FUNCTION: SOUND 0x100090e0
int WaveReadFile(HMMIO hmmioIn, UINT cbRead, BYTE *pbDest, MMCKINFO *pckIn, UINT *cbActualRead)
{
    MMIOINFO mmioinfoIn;
    int nError;
    UINT cT, cbDataIn;

    if (nError = mmioGetInfo(hmmioIn, &mmioinfoIn, 0) != 0)
        goto ERROR_CANNOT_READ;
    cbDataIn = cbRead;
    if (cbDataIn > pckIn->cksize)
        cbDataIn = pckIn->cksize;
    pckIn->cksize -= cbDataIn;
    for (cT = 0; cT < cbDataIn; cT++) {
        if (mmioinfoIn.pchNext == mmioinfoIn.pchEndRead) {
            if ((nError = mmioAdvance(hmmioIn, &mmioinfoIn, MMIO_READ)) != 0)
                goto ERROR_CANNOT_READ;
            if (mmioinfoIn.pchNext == mmioinfoIn.pchEndRead) {
                nError = WAVE_ER_CORRUPTWAVEFILE;
                goto ERROR_CANNOT_READ;
            }
        }
        *((BYTE *)pbDest + cT) = *((BYTE *)mmioinfoIn.pchNext)++;
    }
    if ((nError = mmioSetInfo(hmmioIn, &mmioinfoIn, 0)) != 0)
        goto ERROR_CANNOT_READ;
    *cbActualRead = cbDataIn;
    goto FINISHED_READING;

ERROR_CANNOT_READ:
    *cbActualRead = 0;
FINISHED_READING:
    return nError;
}

/* Closes a file WaveOpenFile opened and frees its format */
// FUNCTION: SOUND 0x100091b0
int WaveCloseReadFile(HMMIO *phmmio, WAVEFORMATEX **ppwfxSrc)
{
    if (*ppwfxSrc != NULL) {
        GlobalFree(*ppwfxSrc);
        *ppwfxSrc = NULL;
    }
    if (*phmmio != NULL) {
        mmioClose(*phmmio, 0);
        *phmmio = NULL;
    }
    return 0;
}
