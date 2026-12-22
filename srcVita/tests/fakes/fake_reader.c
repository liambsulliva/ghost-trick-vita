#include <stdio.h>
#include <string.h>
#include "background_reader.h"
#include "texture_read.h"
#include "fake_reader.h"
#include "file.h"

struct fake_read {
    unsigned int request_id;
    char path[FILE_PATH_MAX];
    int grayscale_level;
};

static struct fake_read pending[BACKGROUND_READER_QUEUE_MAX];
static int pending_count;
static int released_count;
static int reads_are_held;
static int submits_are_refused;
static int start_should_fail;
static int reads_out_of_memory;
static const char *name_that_never_finishes;

void fake_reader_reset(void)
{
    pending_count = 0;
    released_count = 0;
    reads_are_held = 0;
    submits_are_refused = 0;
    start_should_fail = 0;
    reads_out_of_memory = 0;
    name_that_never_finishes = NULL;
}

void fake_reader_never_finish(const char *file_name)
{
    name_that_never_finishes = file_name;
}

void fake_reader_hold_reads(int should_hold)
{
    reads_are_held = should_hold;
}

void fake_reader_refuse_submits(int should_refuse)
{
    submits_are_refused = should_refuse;
}

int fake_reader_pending_count(void)
{
    return pending_count;
}

void fake_reader_release_reads(int count)
{
    released_count = released_count + count;
}

void fake_reader_run_out_of_memory_on_reads(int count)
{
    reads_out_of_memory = count;
}

const char *fake_reader_pending_path(int index)
{
    return pending[index].path;
}

void fake_reader_fail_start(int should_fail)
{
    start_should_fail = should_fail;
}

int background_reader_start(void)
{
    return !start_should_fail;
}

int background_reader_submit(unsigned int request_id, const char *path, int grayscale_level)
{
    if (submits_are_refused || pending_count >= BACKGROUND_READER_QUEUE_MAX) {
        return 0;
    }
    pending[pending_count].request_id = request_id;
    snprintf(pending[pending_count].path, FILE_PATH_MAX, "%s", path);
    pending[pending_count].grayscale_level = grayscale_level;
    pending_count = pending_count + 1;
    return 1;
}

static int first_that_can_finish(void)
{
    int index;

    for (index = 0; index < pending_count; index++) {
        if (name_that_never_finishes == NULL || strstr(pending[index].path, name_that_never_finishes) == NULL) {
            return index;
        }
    }
    return -1;
}

static void complete_pending(int at, struct finished_read *finished)
{
    int index;

    finished->request_id = pending[at].request_id;
    finished->data = NULL;
    finished->size = 0;
    finished->open_us = 0;
    finished->read_us = 0;
    finished->unpack_us = 0;
    if (reads_out_of_memory > 0) {
        reads_out_of_memory = reads_out_of_memory - 1;
        finished->result = FILE_ERR_MEMORY;
    } else {
        texture_read_whole(pending[at].path, pending[at].grayscale_level, finished);
    }
    for (index = at + 1; index < pending_count; index++) {
        pending[index - 1] = pending[index];
    }
    pending_count = pending_count - 1;
}

int background_reader_take_finished(struct finished_read *finished)
{
    if (first_that_can_finish() < 0) {
        return 0;
    }
    if (reads_are_held && released_count == 0) {
        return 0;
    }
    if (released_count > 0) {
        released_count = released_count - 1;
    }
    complete_pending(first_that_can_finish(), finished);
    return 1;
}

void background_reader_wait_for_finished(struct finished_read *finished)
{
    complete_pending(0, finished);
}
