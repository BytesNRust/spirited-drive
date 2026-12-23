/* The Library's card pictures: <project>/card.png as a texture for its row, read once per scan of the workspace, off the window's thread, never per frame. */
#ifndef TNFS_EDITOR_LIBRARY_THUMBS_H
#define TNFS_EDITOR_LIBRARY_THUMBS_H

#include "imgui.h"

struct SDL_Renderer;

/* The picture of row `row`, whose project is in `dir`; 0 when it has no card.png or one that is no picture. */
ImTextureID library_thumb(SDL_Renderer *ren, int row, const char *dir);

/* Every frame: takes the pictures whose reads ended, of rows drawn or not. */
void library_thumbs_collect(SDL_Renderer *ren);

/* 1 while a picture asked for is still being read */
int library_thumbs_pending(void);

/* Forgets every picture (the rows were scanned again). Only before the frame draws any. */
void library_thumbs_clear(void);

#endif
