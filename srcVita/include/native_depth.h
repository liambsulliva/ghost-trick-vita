#ifndef NATIVE_DEPTH_H
#define NATIVE_DEPTH_H

//! on the DS a lower key is in front, because func_0200ad58 leaves an identity projection and func_020570e4 puts an object at key - 0x1000, where the smaller depth wins
enum native_depth {
    NATIVE_DEPTH_FLAME_IN_FRONT = 0x390,
    NATIVE_DEPTH_METEORITE_ARCS = 0x400,
    NATIVE_DEPTH_SPOKES = 0x490,
    NATIVE_DEPTH_BEAM_DARK = 0x550,
    NATIVE_DEPTH_DARKNESS = 0x610,
    NATIVE_DEPTH_EFFECT = 0x800,
    NATIVE_DEPTH_FLAME = 0x910,
    NATIVE_DEPTH_WATER = 0xa00
};

static inline int native_depth_is_in_front(int key, int other_key)
{
    return key < other_key;
}

#endif
