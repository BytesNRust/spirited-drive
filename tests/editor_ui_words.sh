#!/bin/sh
# Words Studio's interface never shows (our rule, 2026-11-20): it names no program of someone else's (say "an external image editor", "your 3D editor").
# Checked in the strings of editor/*.c and editor/*.cpp and of core/formats/*.c (their errors reach the Problems), of studio/*.c (the command line's lines), and in the text a new car's kit is made
# from (editor/art); a comment in the code may name one. A file's own name (NAME.blender.obj, formats/mesh_blender.h) is not a word of the interface.
# usage: editor_ui_words.sh REPO
set -u
repo=$1
words='gimp|blender|photoshop'
names='s/\.blender\././g; s/mesh_blender/mesh/g'
found=$( { for f in "$repo"/editor/*.c "$repo"/editor/*.cpp "$repo"/core/formats/*.c "$repo"/studio/*.c; do sed "$names" "$f" | grep -n -i -E "\"[^\"]*($words)[^\"]*\"" | sed "s|^|$f:|"; done
           grep -r -n -i -E "$words" "$repo"/editor/art --include='*.txt' --include='*.obj' --include='*.mtl' --include='*.ini'; } )
if [ -n "$found" ]; then
    echo "FAIL: Studio's text names another program:" >&2
    echo "$found" >&2
    exit 1
fi
echo "editor_ui_words: ok"
