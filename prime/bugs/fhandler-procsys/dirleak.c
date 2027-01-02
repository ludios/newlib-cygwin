/* opendir() and closedir() of a directory below /proc/sys must not leak handles,
   and posix_getdents() and close() no memory.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <malloc.h>
#include <windows.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DWORD before, after;
  closedir (opendir ("/proc/sys"));
  GetProcessHandleCount (GetCurrentProcess (), &before);
  for (int i = 0; i < 1000; i++)
    {
      DIR *d = opendir ("/proc/sys");
      readdir (d);
      closedir (d);
    }
  GetProcessHandleCount (GetCurrentProcess (), &after);
  printf ("%s: 1000 times opendir() and closedir() of /proc/sys leave %ld more handles open, expected about 0\n",
	  (long) (after - before) > 500 ? "BUG" : "ok", (long) (after - before));
}
