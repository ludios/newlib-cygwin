/* POSIX_MADV_DONTNEED and MADV_DONTNEED destroy data. */
#include "common.h"

int
main ()
{
  setup ();
  char *p = map (NULL, 4 * page, RW, ANON, -1, 0);
  strcpy (p, "data");
  int r = posix_madvise (p, page, POSIX_MADV_DONTNEED);
  printf ("%s: after posix_madvise() = %d, the memory contains \"%s\", "
	  "expected \"data\"\n", strcmp (p, "data") ? "BUG" : "ok", r, p);

  char *s = map (NULL, page, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  strcpy (s, "data");
  r = madvise (s, page, MADV_DONTNEED);
  printf ("%s: after madvise() = %d, the shared memory contains \"%s\", "
	  "expected \"data\"\n", strcmp (s, "data") ? "BUG" : "ok", r, s);

  strcpy (p, "data");
  r = madvise (p + page / 2, page / 2, MADV_DONTNEED);
  printf ("%s: after madvise() = %d for the second half of a page, the first "
	  "half contains \"%s\", expected \"data\"\n",
	  strcmp (p, "data") ? "BUG" : "ok", r, p);
}
