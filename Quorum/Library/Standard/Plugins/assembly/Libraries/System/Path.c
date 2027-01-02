/*
    The system actions of Libraries.System.Path. They only look at the letters in
    a path, and never at the disk.
*/
#include "FilePaths.h"

/* A path is absolute on any platform if it starts with / or \ or a drive, such
   as C:\. */
_Bool Libraries_System_Path_IsPathAbsoluteNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(path, errorPlace)) {
        return 0;
    }
    static const int DRIVE_LETTERS = 2;
    int start = path->size > DRIVE_LETTERS && IsLetter(path->pieces[0]) && path->pieces[1] == ':' ? DRIVE_LETTERS : 0;
    return path->size > start && (path->pieces[start] == '/' || path->pieces[start] == '\\');
}

/* Gives the path with the separators that this platform uses. */
Text *Libraries_System_Path_FixPathSeparatorsNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(path, errorPlace)) {
        return 0;
    }
    return ReplaceSeparators(path, SEPARATOR == '/' ? '\\' : '/');
}
