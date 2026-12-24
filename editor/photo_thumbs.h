/* The Showcase photos' pictures for their rows and their large view: each read once, off the window's thread, never per frame. */
#ifndef TNFS_EDITOR_PHOTO_THUMBS_H
#define TNFS_EDITOR_PHOTO_THUMBS_H

#include "imgui.h"

struct SDL_Renderer;

struct PhotoThumb {
    ImTextureID tex;   /* 0 while it is read, and when there is no such picture */
    int w, h;          /* of the picture, 0 with no tex */
    bool missing;      /* the folder has no readable PNG of this name */
};

/* The photos of the car's folder `dir` are asked for this frame; another folder, another `changes` (the files of the folder were written or removed) or a frame without
 * this call forgets what was read. */
void photo_thumbs_begin(const char *dir, unsigned changes);

/* The picture `name` (or its name.new, not saved yet) of that folder. */
PhotoThumb photo_thumb(const char *name);

/* Every frame: takes the pictures whose reads ended. */
void photo_thumbs_collect(SDL_Renderer *ren);

/* 1 while a picture asked for is still being read */
int photo_thumbs_pending(void);

#endif
