/* MADV_DONTNEED fails for many mappings. */
#include "common.h"

static void
check (const char *what, char *p, size_t len)
{
  int r = madvise (p, len, MADV_DONTNEED);
  printf ("%s: madvise() of %s = %d (%s), expected 0\n", r ? "BUG" : "ok",
	  what, r, r ? strerror (errno) : "");
}

int
main ()
{
  setup ();
  int fd = temp_file (4 * page);
  check ("a private read-only mapping of a file",
	 map (NULL, 4 * page, PROT_READ, MAP_PRIVATE, fd, 0), 4 * page);
  check ("a shared read-only mapping of a file",
	 map (NULL, 4 * page, PROT_READ, MAP_SHARED, fd, 0), 4 * page);
  check ("a shared mapping of a small file",
	 map (NULL, 100, RW, MAP_SHARED, temp_file (100), 0), 100);
  char *p = map (NULL, 4 * page, RW, MAP_PRIVATE, fd, 0);
  memset (p, 'x', 4 * page);
  check ("a private mapping of a file that was written to", p, 4 * page);
  p = map (NULL, 16 * page, RW, NORES, -1, 0);
  p[0] = 1;
  check ("partly used MAP_NORESERVE memory", p, 16 * page);
}
