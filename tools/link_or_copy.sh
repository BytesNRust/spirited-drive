# link_or_copy.sh: source it from a POSIX sh script (". tools/link_or_copy.sh"); defines one function.
#   link_or_copy SRC DST    DST is a symlink to SRC (a file or a folder); under MSYS2, Cygwin or Git Bash, where a native program (the game) does not
#                           follow what `ln -s` makes there, DST is a copy instead. DST's parent folder exists.
link_or_copy() {
    case $(uname -s 2> /dev/null) in
    MINGW* | MSYS* | CYGWIN*) cp -R "$1" "$2" ;;
    *) ln -s "$1" "$2" ;;
    esac
}
