/* The Library's card pictures: <project>/card.png (or, for a Retouch of an original, a picture made from the game's files) as a texture for its row, read once per scan of the workspace, off the window's thread, never per frame. */
#ifndef TNFS_EDITOR_LIBRARY_THUMBS_H
#define TNFS_EDITOR_LIBRARY_THUMBS_H

#include "imgui.h"

struct SDL_Renderer;
extern "C" {
#include "library.h"
}

/* The picture of row `row`, the project `r`; 0 when there is none to show. */
ImTextureID library_thumb(SDL_Renderer *ren, int row, const LibraryRow &r);

/* The folder of the game's files, where an original's picture is made from. A change forgets every picture: only before the frame draws any. */
void library_thumbs_cd(const char *cd);

/* Every frame: takes the pictures whose reads ended, of rows drawn or not. */
void library_thumbs_collect(SDL_Renderer *ren);

/* 1 while a picture asked for is still being read */
int library_thumbs_pending(void);

/* Forgets every picture (the rows were scanned again). Only before the frame draws any. */
void library_thumbs_clear(void);

#endif
