/* A zero-length file has no view. Close the kernel handles after mapping.
 * The mapped bytes remain valid until file_unmap. */
#include "../base/platform.h"
static inline file view_of(HANDLE source) {
  LARGE_INTEGER n;
  if (source == INVALID_HANDLE_VALUE || GetFileType(source) != FILE_TYPE_DISK || !GetFileSizeEx(source, &n) ||
      n.QuadPart < 0)
    return (file){S(""), false};
  if (!n.QuadPart)
    return (file){S(""), true};
  HANDLE section = CreateFileMappingA(source, NULL, PAGE_READONLY, 0, 0, NULL);
  if (!section)
    return (file){S(""), false};
  const char *p = MapViewOfFile(section, FILE_MAP_READ, 0, 0, 0);
  CloseHandle(section);
  return p ? (file){{p, (size_t)n.QuadPart}, true} : (file){S(""), false};
}
static inline file map_windows(const char *path) {
  HANDLE source = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  file view = view_of(source);
  if (source != INVALID_HANDLE_VALUE)
    CloseHandle(source);
  return view;
}
static inline void unmap_windows(file f) {
  if (f.ok && f.text.n)
    UnmapViewOfFile(f.text.p);
}
