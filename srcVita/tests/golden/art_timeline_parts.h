#ifndef ART_TIMELINE_PARTS_H
#define ART_TIMELINE_PARTS_H

struct cached_texture;
struct input_state;
struct script_machine;
struct script_route_pad;

const struct cached_texture *timeline_cache_use(const char *name);
void timeline_cache_read_ahead(const char *name);
void timeline_route_pad_frame(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame);
void timeline_note_mark(const char *what, const char *name, unsigned int tick);

#endif
