#ifndef BACKGROUND_READER_H
#define BACKGROUND_READER_H

#define BACKGROUND_READER_QUEUE_MAX 64

struct finished_read {
    unsigned int request_id;
    int result;
    unsigned char *data;
    unsigned int size;
    unsigned long long open_us;
    unsigned long long read_us;
    unsigned long long unpack_us;
};

int background_reader_start(void);
//* a grayscale level of 0 asks for the colors, and 256 is plain grey
int background_reader_submit(unsigned int request_id, const char *path, int grayscale_level);
void background_reader_make_grayscale(struct finished_read *finished, int level);
int background_reader_take_finished(struct finished_read *finished);
void background_reader_wait_for_finished(struct finished_read *finished);

#endif
