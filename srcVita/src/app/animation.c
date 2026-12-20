#include <stdio.h>
#include <string.h>
#include "animation.h"
#include "memory.h"
#include "text_lines.h"

#define ANIMATION_LINE_MAX 256

struct frame_names {
    char *next;
    const char *last;
};

static const char *after_spaces(const char *text)
{
    while (*text == ' ' || *text == '\t') {
        text = text + 1;
    }
    return text;
}

static int is_digit(char character)
{
    return character >= '0' && character <= '9';
}

static int ends_a_field(char character)
{
    return character == ' ' || character == '\t' || character == '\0' || character == '\r' || character == '\n';
}

static int read_word(const char **cursor, char *word, size_t word_size)
{
    const char *text;
    size_t length;

    text = after_spaces(*cursor);
    length = 0;
    while (!ends_a_field(text[length])) {
        if (length + 1 >= word_size) {
            return 0;
        }
        word[length] = text[length];
        length = length + 1;
    }
    word[length] = '\0';
    *cursor = text + length;
    return length > 0;
}

static int read_count(const char **cursor, unsigned int *value)
{
    const char *text;
    unsigned int count;

    text = after_spaces(*cursor);
    if (!is_digit(*text)) {
        return 0;
    }
    count = 0;
    while (is_digit(*text)) {
        count = count * 10u + (unsigned int)(*text - '0');
        text = text + 1;
    }
    *value = count;
    *cursor = text;
    return ends_a_field(*text);
}

static int read_plain_decimal(const char **cursor, float *value)
{
    const char *text;
    double whole;
    double fraction;
    double fraction_scale;
    int digits;
    int is_negative;

    text = after_spaces(*cursor);
    is_negative = *text == '-';
    if (*text == '-' || *text == '+') {
        text = text + 1;
    }
    whole = 0.0;
    fraction = 0.0;
    fraction_scale = 1.0;
    digits = 0;
    while (is_digit(*text)) {
        whole = whole * 10.0 + (double)(*text - '0');
        text = text + 1;
        digits = digits + 1;
    }
    if (*text == '.') {
        text = text + 1;
        while (is_digit(*text)) {
            fraction = fraction * 10.0 + (double)(*text - '0');
            fraction_scale = fraction_scale * 10.0;
            text = text + 1;
            digits = digits + 1;
        }
    }
    if (digits == 0 || !ends_a_field(*text)) {
        return 0;
    }
    whole = whole + fraction / fraction_scale;
    *value = (float)(is_negative ? -whole : whole);
    *cursor = text;
    return 1;
}

static int read_frame_line_quickly(const char *line, char *name, struct animation_frame *frame)
{
    float *const numbers[] = { &frame->x, &frame->y, &frame->width, &frame->height, &frame->u, &frame->v, &frame->u_size, &frame->v_size };
    const char *cursor;
    size_t index;

    cursor = line + strlen("frame ");
    if (!read_word(&cursor, name, ASSET_NAME_MAX) || !read_count(&cursor, &frame->ticks)) {
        return 0;
    }
    for (index = 0; index < sizeof(numbers) / sizeof(numbers[0]); index++) {
        if (!read_plain_decimal(&cursor, numbers[index])) {
            return 0;
        }
    }
    return 1;
}

static int read_frame_line(const char *line, char *name, struct animation_frame *frame)
{
    int fields_read;

    fields_read = 10;
    if (!read_frame_line_quickly(line, name, frame)) {
        fields_read = sscanf(line, "frame " ASSET_NAME_SCAN " %u %f %f %f %f %f %f %f %f", name, &frame->ticks, &frame->x, &frame->y, &frame->width, &frame->height, &frame->u, &frame->v, &frame->u_size, &frame->v_size);
    }
    if (fields_read != 10) {
        return ANIMATION_ERR_BAD_LINE;
    }
    if (frame->ticks == 0) {
        return ANIMATION_ERR_BAD_TICKS;
    }
    return ANIMATION_OK;
}

static void note_name(struct frame_names *names, const char *name)
{
    size_t size;

    if (names->last != NULL && strcmp(names->last, name) == 0) {
        return;
    }
    size = strlen(name) + 1u;
    memcpy(names->next, name, size);
    names->last = names->next;
    names->next = names->next + size;
}

static int read_one_line(const char *line, struct animation *animation, struct frame_names *names)
{
    if (line[0] == '\0') {
        return ANIMATION_OK;
    }
    if (text_line_starts_with(line, "animation ")) {
        return sscanf(line, "animation " ASSET_NAME_SCAN, animation->name) == 1 ? ANIMATION_OK : ANIMATION_ERR_BAD_LINE;
    }
    if (text_line_starts_with(line, "loops ")) {
        return sscanf(line, "loops %d", &animation->loops) == 1 ? ANIMATION_OK : ANIMATION_ERR_BAD_LINE;
    }
    if (text_line_starts_with(line, "frame ")) {
        char name[ASSET_NAME_MAX];
        int result;

        result = read_frame_line(line, name, &animation->frames[animation->frame_count]);
        if (result == ANIMATION_OK) {
            note_name(names, name);
            animation->frames[animation->frame_count].texture_name = names->last;
            animation->frame_count = animation->frame_count + 1;
        }
        return result;
    }
    return ANIMATION_ERR_BAD_LINE;
}

static unsigned int bytes_a_new_name_takes(const char *line, char *last_name)
{
    char name[ASSET_NAME_MAX];
    const char *cursor;

    cursor = line + strlen("frame ");
    if (!read_word(&cursor, name, sizeof(name))) {
        last_name[0] = '\0';
        return ASSET_NAME_MAX;
    }
    if (strcmp(name, last_name) == 0) {
        return 0;
    }
    strcpy(last_name, name);
    return (unsigned int)strlen(name) + 1u;
}

static unsigned int count_frame_lines(const char *text, unsigned int text_size, unsigned int *name_bytes)
{
    char line[ANIMATION_LINE_MAX];
    char last_name[ASSET_NAME_MAX];
    unsigned int offset;
    unsigned int count;

    count = 0;
    offset = 0;
    *name_bytes = 0;
    last_name[0] = '\0';
    while (offset < text_size) {
        offset = text_lines_read_next(text, text_size, offset, line, sizeof(line));
        if (text_line_starts_with(line, "frame ")) {
            *name_bytes = *name_bytes + bytes_a_new_name_takes(line, last_name);
            count = count + 1;
        }
    }
    return count;
}

static int read_all_lines(const char *text, unsigned int text_size, struct animation *animation, struct frame_names *names)
{
    char line[ANIMATION_LINE_MAX];
    unsigned int offset;
    int result;

    offset = 0;
    while (offset < text_size) {
        offset = text_lines_read_next(text, text_size, offset, line, sizeof(line));
        result = read_one_line(line, animation, names);
        if (result != ANIMATION_OK) {
            return result;
        }
    }
    if (animation->frame_count == 0) {
        return ANIMATION_ERR_EMPTY;
    }
    return ANIMATION_OK;
}

int animation_parse(const char *text, unsigned int text_size, struct animation *animation)
{
    struct frame_names names;
    unsigned int frame_total;
    unsigned int name_bytes;
    int result;

    animation->name[0] = '\0';
    animation->loops = 0;
    animation->frame_count = 0;
    animation->frames = NULL;
    names.next = NULL;
    names.last = NULL;

    frame_total = count_frame_lines(text, text_size, &name_bytes);
    if (frame_total > ANIMATION_FRAME_MAX) {
        return ANIMATION_ERR_TOO_MANY_FRAMES;
    }
    if (frame_total > 0) {
        animation->frames = mem_alloc(frame_total * sizeof(struct animation_frame) + name_bytes);
        if (animation->frames == NULL) {
            return ANIMATION_ERR_NO_MEMORY;
        }
        names.next = (char *)&animation->frames[frame_total];
    }
    result = read_all_lines(text, text_size, animation, &names);
    if (result != ANIMATION_OK) {
        animation_free_frames(animation);
    }
    return result;
}

void animation_free_frames(struct animation *animation)
{
    mem_free(animation->frames);
    animation->frames = NULL;
}

int animation_frame_is_blank(const struct animation_frame *frame)
{
    return strcmp(frame->texture_name, ANIMATION_BLANK_TEXTURE) == 0;
}

static unsigned long long frame_duration_us(const struct animation_frame *frame)
{
    return (unsigned long long)frame->ticks * 1000000ULL / TICKS_PER_SECOND;
}

void animation_player_start(struct animation_player *player, const struct animation *animation)
{
    player->animation = animation;
    player->frame_index = 0;
    player->time_in_frame_us = 0;
    player->late_frame_count = 0;
    player->waiting_for_frame = 0;
    player->is_finished = 0;
    memset(player->frame_was_shown, 0, sizeof(player->frame_was_shown));
    player->frame_was_shown[0] = 1;
}

static int next_frame_index(const struct animation *animation, unsigned int frame_index)
{
    if (frame_index + 1 < animation->frame_count) {
        return (int)frame_index + 1;
    }
    if (animation->loops) {
        return 0;
    }
    return -1;
}

static void move_to_frame_for_elapsed_time(struct animation_player *player, unsigned long long elapsed_us, animation_frame_ready_check frame_is_ready)
{
    const struct animation *animation;
    unsigned long long duration_us;
    int next_index;

    animation = player->animation;
    if (animation == NULL || player->is_finished) {
        return;
    }
    player->time_in_frame_us = player->time_in_frame_us + elapsed_us;
    while (1) {
        duration_us = frame_duration_us(&animation->frames[player->frame_index]);
        if (player->time_in_frame_us < duration_us) {
            return;
        }
        next_index = next_frame_index(animation, player->frame_index);
        if (next_index < 0) {
            player->is_finished = 1;
            player->time_in_frame_us = 0;
            return;
        }
        if (frame_is_ready != NULL && !frame_is_ready(&animation->frames[next_index])) {
            if (!player->waiting_for_frame) {
                player->waiting_for_frame = 1;
                player->late_frame_count = player->late_frame_count + 1;
            }
            player->time_in_frame_us = duration_us;
            return;
        }
        player->waiting_for_frame = 0;
        player->time_in_frame_us = player->time_in_frame_us - duration_us;
        player->frame_index = (unsigned int)next_index;
    }
}

void animation_player_advance(struct animation_player *player, unsigned long long elapsed_us, animation_frame_ready_check frame_is_ready)
{
    move_to_frame_for_elapsed_time(player, elapsed_us, frame_is_ready);
    if (player->animation != NULL) {
        player->frame_was_shown[player->frame_index] = 1;
    }
}

void animation_player_show_frame(struct animation_player *player, unsigned int frame_index)
{
    if (player->animation == NULL) {
        return;
    }
    if (frame_index >= player->animation->frame_count) {
        frame_index = player->animation->frame_count - 1;
    }
    player->frame_index = frame_index;
    player->frame_was_shown[frame_index] = 1;
}

unsigned int animation_player_count_shown_frames(const struct animation_player *player)
{
    unsigned int count;
    unsigned int index;

    count = 0;
    if (player->animation == NULL) {
        return 0;
    }
    for (index = 0; index < player->animation->frame_count; index++) {
        if (player->frame_was_shown[index]) {
            count = count + 1;
        }
    }
    return count;
}

const struct animation_frame *animation_player_current_frame(const struct animation_player *player)
{
    if (player->animation == NULL) {
        return NULL;
    }
    return &player->animation->frames[player->frame_index];
}
