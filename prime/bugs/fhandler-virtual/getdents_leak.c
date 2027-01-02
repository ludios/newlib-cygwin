/* close() must free what posix_getdents() has allocated.  (See also getdents_exec.c.) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <malloc.h>
#include <windows.h>

static char buf[65536];

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DWORD h0 = 0, h1;
  long m0 = 0, m1;
  for (int i = 0; i < 1010; i++)
    {
      if (i == 10)
	{
	  m0 = mallinfo ().uordblks;
	  GetProcessHandleCount (GetCurrentProcess (), &h0);
	}
      int fd = open ("/proc", O_RDONLY);
      posix_getdents (fd, buf, sizeof buf, 0);
      close (fd);
    }
  m1 = mallinfo ().uordblks;
  GetProcessHandleCount (GetCurrentProcess (), &h1);
  printf ("%s: 1000 times open (\"/proc\"), posix_getdents(), close() leaked %ld bytes and %d handles, expected 0\n",
	  m1 - m0 > 10000 || h1 - h0 > 100 ? "BUG" : "ok", m1 - m0, (int) (h1 - h0));
  return 0;
}
