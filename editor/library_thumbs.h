/* The Library's card pictures: <project>/card.png as a texture for its row, read once per scan of the workspace and never per frame. */
#ifndef TNFS_EDITOR_LIBRARY_THUMBS_H
#define TNFS_EDITOR_LIBRARY_THUMBS_H

#include "imgui.h"

struct SDL_Renderer;

/* The picture of row `row`, whose project is in `dir`; 0 when it has no card.png or one that is no picture. */
ImTextureID library_thumb(SDL_Renderer *ren, int row, const char *dir);

/* Forgets every picture (the rows were scanned again). Only before the frame draws any. */
void library_thumbs_clear(void);

#endif
