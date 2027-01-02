/* Pages beyond the end of a file get mixed up with MAP_NORESERVE memory. */
#include "common.h"

int
main ()
{
  setup ();
  int fd = temp_file (1);
  char *p = map (NULL, 4 * page, RW, MAP_SHARED, fd, page);
  munmap (p + 2 * page, 2 * page);
  char *q = map (NULL, 2 * page, RW, NORES, -1, 0);
  int sig = try_write (q);
  printf ("%s: write to new anonymous memory gets signal %d, expected none\n",
	  sig ? "BUG" : "ok", sig);
}
