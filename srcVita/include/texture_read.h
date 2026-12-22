#ifndef TEXTURE_READ_H
#define TEXTURE_READ_H

#include "background_reader.h"

void texture_read_whole(const char *path, int grayscale_level, struct finished_read *finished);

#endif
