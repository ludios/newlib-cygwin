/* MAP_AUTOGROW with an offset and a file that can't be written to. */
#include "common.h"

int
main ()
{
  setup ();
  close (open ("autogrow.data", O_RDWR | O_CREAT | O_TRUNC, 0644));
  truncate ("autogrow.data", 4 * page);
  int fd = open ("autogrow.data", O_RDONLY);
  void *p = mmap (NULL, 2 * page, PROT_READ, MAP_SHARED | MAP_AUTOGROW, fd, 0);
  void *q = mmap (NULL, 2 * page, PROT_READ, MAP_SHARED | MAP_AUTOGROW, fd,
		  2 * page);
  printf ("%s: mmap() of the first half of the file %s, of the second half "
	  "%s, expected success for both\n",
	  p == MAP_FAILED || q == MAP_FAILED ? "BUG" : "ok",
	  p == MAP_FAILED ? "fails" : "works", q == MAP_FAILED ? "fails" : "works");
  unlink ("autogrow.data");
}
