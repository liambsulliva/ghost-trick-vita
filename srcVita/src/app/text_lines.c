#include <stdio.h>
#include <string.h>
#include "text_lines.h"

#define EXPANDED_SCRIPT_SUFFIX "_Expand"

unsigned int text_lines_read_next(const char *text, unsigned int text_size, unsigned int offset, char *line, unsigned int line_size)
{
    unsigned int length;

    length = 0;
    while (offset < text_size && text[offset] != '\n') {
        if (text[offset] != '\r' && length + 1 < line_size) {
            line[length] = text[offset];
            length = length + 1;
        }
        offset = offset + 1;
    }
    line[length] = '\0';
    if (offset < text_size) {
        offset = offset + 1;
    }
    return offset;
}

int text_line_starts_with(const char *line, const char *word)
{
    return strncmp(line, word, strlen(word)) == 0;
}

//* a script whose text for a label differs from the plain row has its own row, named by own_labels.py
void text_own_label(const char *script, const char *label, char *own_label, unsigned int size)
{
    const char *short_name;
    const char *suffix;

    short_name = strrchr(script, '-');
    short_name = short_name != NULL ? short_name + 1 : script;
    suffix = strstr(short_name, EXPANDED_SCRIPT_SUFFIX);
    snprintf(own_label, size, "%s-%.*s", label, (int)(suffix != NULL ? (size_t)(suffix - short_name) : strlen(short_name)), short_name);
}
