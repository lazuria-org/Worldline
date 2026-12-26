/* Files, mapped to memory. */
#ifndef WL_FILE_H
#define WL_FILE_H
#include "../base/capsule.h"

typedef struct { str text; bool ok; } file;
file file_map(const char *path); /* read-only; an empty file is ok and empty, a folder or a missing file is not ok */
void file_unmap(file f);
#endif
