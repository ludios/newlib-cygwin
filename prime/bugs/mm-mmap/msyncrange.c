/* msync() fails for mappings that are longer than the file. */
#include "common.h"

static void
check (const char *what, int r)
{
  printf ("%s: msync() of %s = %d (%s), expected 0\n", r ? "BUG" : "ok",
	  what, r, r ? strerror (errno) : "");
}

int
main ()
{
  setup ();
  int fd = temp_file (100);
  char *p = map (NULL, page, RW, MAP_SHARED, fd, 0);
  p[0] = 'x';
  check ("one page for a file of 100 bytes", msync (p, page, MS_SYNC));
  p = map (NULL, 3 * page, RW, MAP_SHARED, fd, 0);
  p[0] = 'y';
  check ("3 pages for a file of 100 bytes", msync (p, 3 * page, MS_SYNC));
  char *q = map (NULL, 2 * page, RW, ANON, -1, 0);
  munmap (q, 2 * page);
  fd = temp_file (2 * page);
  q = map (q, page, RW, MAP_SHARED | MAP_FIXED, fd, 0);
  map (q + page, page, RW, MAP_SHARED | MAP_FIXED, fd, page);
  check ("two adjacent mappings", msync (q, 2 * page, MS_SYNC));
}
