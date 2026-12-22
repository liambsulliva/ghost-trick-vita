#ifndef READ_AHEAD_H
#define READ_AHEAD_H

#define READ_AHEAD_POINT_MAX 32768
#define READ_AHEAD_PLAN_MAX 256
#define READ_AHEAD_LOOKAHEAD_TICKS 600
//* a player who skips through talk covers one window in about a second, and a song can take two to load
#define READ_AHEAD_SONG_WINDOWS 3u
#define READ_AHEAD_KEEP_BEHIND_TICKS 30
#define READ_AHEAD_STEPS_BETWEEN_SOUND_ASKS 15

void read_ahead_clear(void);
int read_ahead_use_timeline(const char *text, unsigned int text_size);
void read_ahead_add_text(const char *script_name, const char *text, unsigned int text_size);
void read_ahead_note_song(const char *name, unsigned int tick);
void read_ahead_note_mark(const char *what, const char *name, unsigned int tick);
int read_ahead_step(unsigned int tick);
unsigned int read_ahead_planned_tick(unsigned int tick);
const char *read_ahead_next_script(void);
const char *read_ahead_next_script_of(const char *script_name, int chapter_mark);
void read_ahead_set_lookahead_scale(int scale);

#endif
