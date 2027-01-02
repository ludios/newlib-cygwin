/* stat() on objects below /proc/sys whose names aren't ASCII.  */
#include "nt.h"
#include <locale.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  wchar_t w[100];
  char path[100];
  struct stat a, b;
  swprintf (w, 100, L"\\BaseNamedObjects\\procsys-M\x00fcller-%d", getpid ());
  make ('e', NULL, w, NULL);
  swprintf (w, 100, L"\\BaseNamedObjects\\procsys-Mueller-%d", getpid ());
  make ('e', NULL, w, NULL);
  sprintf (path, "/proc/sys/BaseNamedObjects/procsys-Mueller-%d", getpid ());
  if (lstat (path, &a))
    perror (path);
  sprintf (path, "/proc/sys/BaseNamedObjects/procsys-M\303\274ller-%d", getpid ());
  if (lstat (path, &b))
    perror (path);
  printf ("%s: lstat() on an event with an umlaut in its name returns mode %#o, expected %#o, as for other events\n",
	  a.st_mode == b.st_mode ? "ok" : "BUG", b.st_mode, a.st_mode);
}
