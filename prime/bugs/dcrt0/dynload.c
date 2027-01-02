/* A Windows program that loads cygwin1.dll with LoadLibrary() and calls
   cygwin_dll_init(): every function that takes a path fails with EFAULT. */
#include "native.h"

static void
work (void)
{
  load_cygwin ();
  GET (int, open, (const char *, int, ...));
  GET (int, access, (const char *, int));
  GET (int *, __errno, (void));
  int fd = open ("/dev/null", 0);
  print ("%s: open (\"/dev/null\", O_RDONLY) = %d, errno %d, expected a descriptor\n",
	 fd < 0 ? "BUG" : "ok", fd, fd < 0 ? *__errno () : 0);
  int r = access ("/", 0);
  print ("%s: access (\"/\", F_OK) = %d, errno %d, expected 0\n",
	 r ? "BUG" : "ok", r, r ? *__errno () : 0);
}
