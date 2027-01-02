/* glob() sets errno to 0. */
#include <stdio.h>
#include <errno.h>
#include <glob.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  glob_t g;
  errno = E2BIG;
  int ret = glob ("/b*", 0, NULL, &g);
  printf ("%s: glob () returned %d, and then errno is %d; expected: %d\n",
	  errno ? "ok" : "BUG", ret, errno, E2BIG);
  return 0;
}
