/* A shared anonymous mapping becomes a part of a file. */
#include "common.h"

int
main ()
{
  char buf[10] = "";
  setup ();
  int fd = open ("anonlist.data", O_RDWR | O_CREAT | O_TRUNC, 0644);
  for (size_t i = 0; i < 4 * page; i++)
    write (fd, "f", 1);
  /* The first mapping of the process is one of a file. */
  char *p = map (NULL, 4 * page, RW, MAP_SHARED, fd, 0);
  munmap (p, 4 * page);
  map (NULL, page, RW, ANON, -1, 0);
  p = map (NULL, 4 * page, RW, MAP_SHARED, fd, 0);
  munmap (p + 2 * page, 2 * page);

  char *q = map (NULL, 2 * page, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  printf ("%s: new anonymous memory contains 0x%x, expected 0\n",
	  q[0] ? "BUG" : "ok", q[0]);
  strcpy (q, "secret");
  pread (fd, buf, 6, 2 * page);
  printf ("%s: after a write to that memory, the file contains \"%s\", "
	  "expected \"ffffff\"\n", strcmp (buf, "ffffff") ? "BUG" : "ok", buf);
  unlink ("anonlist.data");
}
