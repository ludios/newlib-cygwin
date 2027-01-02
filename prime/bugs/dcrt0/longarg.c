/* A quoted argument of more than 8185 bytes gets cut. */
#include "launch.h"

int
main (int argc, char **argv)
{
  static char line[40000];

  child (argc, argv);
  for (size_t n = 8000; n <= 32000; n *= 2)
    {
      strcpy (line, "p \"");
      memset (line + 3, 'a', n);
      strcpy (line + 3 + n, "\"");
      DWORD code = launch (line);
      size_t got = strlen (out) - strlen ("[p][]");
      printf ("%s: quoted argument of %zu bytes -> exit code 0x%lx, the program got %zu bytes\n",
	      got == n ? "ok" : "BUG", n, code, got);
    }
}
