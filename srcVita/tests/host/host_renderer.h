#ifndef HOST_RENDERER_H
#define HOST_RENDERER_H

int host_renderer_save_screen(const char *path);
void host_renderer_shrink_screen(unsigned char *rgb, int columns, int rows);
int host_renderer_lit_pixels(int first_column, int last_column);

#endif
