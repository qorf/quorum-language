/*
    The system action of Libraries.Data.Formats.DataEncoder.
*/
#include "../../System/WholeFile.h"
#include "Libraries/Data/Formats/Base64.h"
#include "Libraries/System/File.h"

/* Gives the name that a web page uses for a kind of image, from its file's
   extension. Most are the same as the extension. */
static Text *GetImageType(const Text *path) {
    Text *name = GetNamePart(path);
    KEEP_REFERENCE(keptName, name);
    int dot = name->size - 1;
    while (dot > 0 && name->pieces[dot] != '.') {
        dot--;
    }
    /* A name that starts with its only dot has no extension. */
    Text *extension = CopyPathPart(name, dot > 0 ? dot + 1 : name->size, name->size);
    if (MatchesLetters(extension, "jpg") || MatchesLetters(extension, "jpeg")) {
        return MakeFileText("jpeg");
    }
    return MatchesLetters(extension, "svg") ? MakeFileText("svg+xml") : extension;
}

Text *Libraries_Data_Formats_DataEncoder_EncodeImageAsDataURI_Libraries_System_File(void *me, ObjectData *data, void *file, ErrorPlace *errorPlace) {
    Text *path = Call_Libraries_System_File_GetAbsolutePath(file, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptPath, path);
    void *bytes = ReadToByteArray(path, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    if (bytes == 0) {
        errorPlace->kind = FILE_NOT_FOUND_ERROR;
        errorPlace->message = path;
        return 0;
    }
    KEEP_REFERENCE(keptBytes, bytes);
    void *encoder = New_Libraries_Data_Formats_Base64(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptEncoder, encoder);
    Text *encoded = Call_Libraries_Data_Formats_Base64_Encode(encoder, bytes, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptEncoded, encoded);
    return FillInText("data:image/%;base64,%", GetImageType(path), encoded, 0);
}
