/* opendir() on an empty object directory below /proc/sys must work.  */
#include "nt.h"

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  wchar_t w[100];
  char dir[100];
  swprintf (w, 100, L"\\BaseNamedObjects\\procsys-%d", getpid ());
  sprintf (dir, "/proc/sys/BaseNamedObjects/procsys-%d", getpid ());
  HANDLE h = make ('d', NULL, w, NULL);
  DIR *d = opendir (dir);
  if (!d)
    printf ("BUG: opendir() of an empty object directory fails with errno %d (%s), expected: works\n", errno, strerror (errno));
  else
    {
      int n = 0;
      while (readdir (d))
	n++;
      printf ("ok: opendir() works, readdir() finds %d entries\n", n);
    }
}
