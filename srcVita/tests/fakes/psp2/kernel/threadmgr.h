#ifndef FAKE_PSP2_KERNEL_THREADMGR_H
#define FAKE_PSP2_KERNEL_THREADMGR_H

#define SCE_KERNEL_CPU_MASK_USER_1 0x00020000

typedef int SceUID;
typedef unsigned int SceSize;
typedef int (*SceKernelThreadEntry)(SceSize args, void *argp);

SceUID sceKernelCreateSema(const char *name, unsigned int attr, int initVal, int maxVal, void *option);
int sceKernelWaitSema(SceUID semaid, int signal, unsigned int *timeout);
int sceKernelSignalSema(SceUID semaid, int signal);
SceUID sceKernelCreateThread(const char *name, SceKernelThreadEntry entry, int initPriority, SceSize stackSize, unsigned int attr, int cpuAffinityMask, const void *option);
int sceKernelStartThread(SceUID thid, SceSize arglen, void *argp);
int sceKernelDelayThread(unsigned int delay);

#endif
