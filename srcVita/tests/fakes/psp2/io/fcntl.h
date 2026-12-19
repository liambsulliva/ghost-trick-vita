#ifndef FAKE_PSP2_IO_FCNTL_H
#define FAKE_PSP2_IO_FCNTL_H

#define SCE_O_WRONLY 0x0002
#define SCE_O_CREAT 0x0200
#define SCE_O_TRUNC 0x0400

int sceIoOpen(const char *file, int flags, int mode);
int sceIoClose(int fd);
int sceIoWrite(int fd, const void *data, unsigned int size);

#endif
