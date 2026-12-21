#ifndef HELD_MEMORY_H
#define HELD_MEMORY_H

#define HELD_TRACK_BYTES (14u * 1024u * 1024u + 512u * 1024u)
#define HELD_SOUND_FILE_BYTES (512u * 1024u)
#define HELD_SCRIPT_FILE_BYTES (2u * 1024u * 1024u)
#define HELD_CLIPS_BYTES (32u * 1024u * 1024u)
#define HELD_CLIP_MAX 128

enum held_block {
    HELD_TRACK,
    HELD_NEXT_TRACK,
    HELD_SOUND_FILE,
    HELD_SCRIPT_FILE,
    HELD_BLOCK_COUNT
};

int held_memory_reserve(void);
void held_memory_forget(void);

unsigned char *held_memory_take(enum held_block block, unsigned int size);
void held_memory_give_back(unsigned char *data);
int held_memory_read_file(enum held_block block, const char *path, unsigned char **data, unsigned int *size);

void *held_memory_take_clip(unsigned int size);
void held_memory_give_back_clip(void *clip);

#endif
