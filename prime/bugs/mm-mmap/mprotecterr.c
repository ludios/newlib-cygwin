/* Wrong results of mprotect(). */
#include "common.h"

int
main ()
{
  setup ();
  int fd = temp_file (0);
  char *p = map (NULL, page, RW, MAP_SHARED, fd, 0);
  errno = 0;
  int r = mprotect (p, page, PROT_READ);
  printf ("%s: mprotect() of a page beyond the end of a file = %d, errno %d, "
	  "expected 0\n", r ? "BUG" : "ok", r, errno);

  p = map (NULL, page, RW, ANON, -1, 0);
  r = mprotect (p, 0, PROT_READ);
  printf ("%s: mprotect() of 0 bytes = %d (%s), expected 0\n",
	  r ? "BUG" : "ok", r, r ? strerror (errno) : "");

  /* A range with a mapping of a read-only file and an anonymous one. */
  p = map (NULL, 2 * page, PROT_READ, ANON, -1, 0);
  munmap (p, 2 * page);
  map (p + page, page, PROT_READ, ANON | MAP_FIXED, -1, 0);
  char name[] = "mprotecterr.XXXXXX";
  fd = mkstemp (name);
  char *buf = calloc (1, page);
  write (fd, buf, page);
  close (fd);
  fd = open (name, O_RDONLY);
  map (p, page, PROT_READ, MAP_SHARED | MAP_FIXED, fd, 0);
  r = mprotect (p, 2 * page, RW);
  printf ("%s: mprotect() of a read-only file and anonymous memory = %d, "
	  "then writing to the file's page gets signal %d, expected -1\n",
	  r == -1 ? "ok" : "BUG", r, try_write (p));
  unlink (name);

  p = map (NULL, 2 * page, RW, ANON, -1, 0);
  munmap (p + page, page);
  r = mprotect (p + page, page, RW);
  printf ("%s: mprotect() after munmap() = %d, then writing gets signal %d, "
	  "expected -1 and %d\n", r == -1 ? "ok" : "BUG", r,
	  try_write (p + page), SIGSEGV);
}
