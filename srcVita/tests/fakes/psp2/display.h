#ifndef FAKE_PSP2_DISPLAY_H
#define FAKE_PSP2_DISPLAY_H

#define SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 0u
#define SCE_DISPLAY_SETBUF_NEXTFRAME 1

typedef struct SceDisplayFrameBuf {
    unsigned int size;
    void *base;
    unsigned int pitch;
    unsigned int pixelformat;
    unsigned int width;
    unsigned int height;
} SceDisplayFrameBuf;

int sceDisplayGetFrameBuf(SceDisplayFrameBuf *pParam, int sync);
int sceDisplayGetVcount(void);
int sceDisplayWaitVblankStart(void);

#endif
