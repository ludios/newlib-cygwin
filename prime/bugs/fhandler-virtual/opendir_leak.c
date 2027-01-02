/* opendir() must not leak memory when it fails.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <malloc.h>

static void
test (const char *name)
{
  int e = 0;
  long m0 = mallinfo ().uordblks;
  for (int i = 0; i < 1000; i++)
    {
      DIR *d = opendir (name);
      e = errno;
      if (d)
	{
	  closedir (d);
	  e = 0;
	}
    }
  long m = mallinfo ().uordblks - m0;
  printf ("%s: 1000 times opendir (\"%s\") (%s) leaked %ld bytes, expected 0\n", m > 10000 ? "BUG" : "ok", name, strerror (e), m);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("/proc");
  test ("/proc/registry/HKEY_LOCAL_MACHINE/SECURITY");
  while (open ("/dev/null", O_RDONLY) >= 0)
    ;
  test ("/tmp");
  test ("/proc");
  return 0;
}
