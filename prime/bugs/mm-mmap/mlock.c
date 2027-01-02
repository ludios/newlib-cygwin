/* mlock() fails if anything else in the 64 KB around is not committed. */
#include "common.h"

static void
check (const char *what, int r)
{
  printf ("%s: mlock() of %s = %d (%s), expected 0\n", r ? "BUG" : "ok",
	  what, r, r ? strerror (errno) : "");
}

int
main ()
{
  char password[100];
  setup ();
  check ("a local variable", mlock (password, sizeof password));
  int fd = temp_file (1000);
  char *p = map (NULL, 1000, PROT_READ, MAP_SHARED, fd, 0);
  check ("the mapping of a small file", mlock (p, 1000));
}
