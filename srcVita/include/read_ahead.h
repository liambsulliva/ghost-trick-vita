#ifndef READ_AHEAD_H
#define READ_AHEAD_H

#define READ_AHEAD_POINT_MAX 32768
#define READ_AHEAD_PLAN_MAX 256
#define READ_AHEAD_LOOKAHEAD_TICKS 600
//* a player who skips through talk covers one window in about a second, and a song can take two to load
#define READ_AHEAD_SONG_WINDOWS 3u
#define READ_AHEAD_KEEP_BEHIND_TICKS 30
//* a start waits for the sounds of its first second, and for a song due before a slow read of two seconds could end
#define READ_AHEAD_START_SOUND_TICKS 60u
#define READ_AHEAD_START_SONG_TICKS 240u
#define READ_AHEAD_START_ART_TICKS 60u
#define READ_AHEAD_STEPS_BETWEEN_SOUND_ASKS 15

void read_ahead_clear(void);
int read_ahead_use_timeline(const char *text, unsigned int text_size);
void read_ahead_add_text(const char *script_name, const char *text, unsigned int text_size);
void read_ahead_note_song(const char *name, unsigned int tick);
void read_ahead_note_mark(const char *what, const char *name, unsigned int tick);
int read_ahead_prepare_the_start_of(const char *script_name);
int read_ahead_start_is_ready(const char *script_name);
void read_ahead_read_the_art_of_the_start(const char *script_name);
int read_ahead_start_can_skip(const char *script_name, const char *texture_name);
int read_ahead_step(unsigned int tick);
unsigned int read_ahead_planned_tick(unsigned int tick);
const char *read_ahead_next_script(void);
const char *read_ahead_next_script_of(const char *script_name, int chapter_mark);
void read_ahead_set_lookahead_scale(int scale);

#endif
