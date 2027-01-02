/* If a program that isn't a Cygwin one starts a Cygwin program with a quoted
   argument of more than 8186 characters, glob() cuts it off. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <glob.h>
#include <wchar.h>
#include <windows.h>
#include <sys/cygwin.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      size_t len = strlen (argv[1]);
      size_t want = atoi (argv[2]);
      printf ("%s: the child got an argument of %zu characters; expected: %zu\n",
	      len == want ? "ok" : "BUG", len, want);
      return 0;
    }

  static char pattern[10001];
  memset (pattern, 'x', 10000);
  glob_t g;
  int ret = glob (pattern, GLOB_NOCHECK, NULL, &g);
  size_t len = ret ? 0 : strlen (g.gl_pathv[0]);
  printf ("%s: glob (10000 * 'x', GLOB_NOCHECK) returned %d and a string of %zu "
	  "characters; expected: 0 and 10000\n",
	  len == 10000 ? "ok" : "BUG", ret, len);

  static wchar_t self[32768], cmd[32768];
  GetModuleFileNameW (NULL, self, 32768);
  int n = swprintf (cmd, 32768, L"longarg \"");
  for (int i = 0; i < 10000; i++)
    cmd[n++] = i % 10 ? L'x' : L' ';
  wcscpy (cmd + n, L"\" 10000");
  STARTUPINFOW si = { .cb = sizeof si };
  PROCESS_INFORMATION pi;
  if (!CreateProcessW (self, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    printf ("CreateProcessW: error %lu\n", GetLastError ());
  else
    WaitForSingleObject (pi.hProcess, 10000);
  return 0;
}
