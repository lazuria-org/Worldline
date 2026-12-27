/* MinGW provides readdir but not scandir. Keep names until all workers join. */
#include <stdlib.h>
static int script_order(const void *a, const void *b) {
  const struct dirent *const *x = a, *const *y = b;
  return strcmp((*x)->d_name, (*y)->d_name);
}
static int script_entries(const char *folder, struct dirent ***out) {
  DIR *d = opendir(folder);
  if (!d)
    return -1;
  size_t count = 0, room = 0;
  struct dirent **entries = NULL;
  for (struct dirent *e; (e = readdir(d));) {
    if (!is_script(e))
      continue;
    if (count == room) {
      if (room > INT_MAX / 2)
        die("too many scripts");
      room = room ? room * 2 : 32;
      entries = realloc(entries, room * sizeof *entries);
      if (!entries)
        die("not enough memory for script names");
    }
    entries[count] = malloc(sizeof *e);
    if (!entries[count])
      die("cannot store script");
    *entries[count++] = *e;
  }
  closedir(d);
  if (count)
    qsort(entries, count, sizeof *entries, script_order);
  *out = entries;
  return (int)count;
}
