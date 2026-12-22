#ifndef FATE_METER_H
#define FATE_METER_H

struct fate_meter_look {
    int movie_frame;
    float alpha;
};

int fate_meter_ticks(int level_from, int level_to);
struct fate_meter_look fate_meter_look_at(int level_from, int level_to, int tick);

#endif
