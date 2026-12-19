#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "clock.h"
#include "file.h"
#include "log_sink.h"
#include "run_log.h"

#ifdef DEBUG_BUILD

#define LOG_FOR_TOOLS_LAUNCH_MARKER "--- launch"

static unsigned long long log_start_us;
static void (*note_line_now)(const char *line);

void run_log_watch(void (*note_line)(const char *line))
{
    note_line_now = note_line;
}

void run_log_open(const char *path)
{
    log_start_us = clock_now_us();
    log_sink_start(path);
    run_log_write(LOG_FOR_TOOLS_LAUNCH_MARKER);
    run_log_write("log start_us=%llu", log_start_us);
}

void run_log_write(const char *format, ...)
{
    char message[RUN_LOG_LINE_MAX];
    char line[RUN_LOG_LINE_MAX + 32];
    unsigned long long elapsed_ms;
    int line_length;
    va_list arguments;

    va_start(arguments, format);
    vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);

    if (note_line_now != NULL) {
        note_line_now(message);
    }
    elapsed_ms = (clock_now_us() - log_start_us) / 1000;
    line_length = snprintf(line, sizeof(line), "[%7llu.%03llu] %s\n", elapsed_ms / 1000, elapsed_ms % 1000, message);
    if (line_length < 0) {
        return;
    }
    if (line_length >= (int)sizeof(line)) {
        line_length = (int)sizeof(line) - 1;
    }
    log_sink_write(line, (unsigned int)line_length);
}

void run_log_flush(void)
{
    log_sink_flush();
}

#else

void run_log_open(const char *path)
{
    char earlier_part_path[RUN_LOG_LINE_MAX];

    file_delete(path);
    snprintf(earlier_part_path, sizeof(earlier_part_path), "%s%s", path, LOG_SINK_EARLIER_PART_SUFFIX);
    file_delete(earlier_part_path);
}

void run_log_write(const char *format, ...)
{
    (void)format;
}

void run_log_flush(void)
{
}

#endif
