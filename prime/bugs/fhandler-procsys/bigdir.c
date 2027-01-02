/* opendir() on an object directory with many objects must work.  */
#include "nt.h"
#define COUNT 8000

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  wchar_t w[100];
  char dir[100];
  swprintf (w, 100, L"\\BaseNamedObjects\\procsys-%d", getpid ());
  sprintf (dir, "/proc/sys/BaseNamedObjects/procsys-%d", getpid ());
  HANDLE h = make ('d', NULL, w, NULL);
  for (int i = 0; i < COUNT; i++)
    {
      swprintf (w, 100, L"an-event-with-a-medium-name-%d", i);
      make ('e', h, w, NULL);
    }
  DIR *d = opendir (dir);
  if (!d)
    printf ("BUG: opendir() of a directory with %d objects fails with errno %d (%s), expected: works\n", COUNT, errno, strerror (errno));
  else
    {
      int n = 0;
      while (readdir (d))
	n++;
      printf ("%s: opendir() works, readdir() finds %d entries, expected %d\n", n == COUNT + 2 ? "ok" : "BUG", n, COUNT + 2);
    }
}
