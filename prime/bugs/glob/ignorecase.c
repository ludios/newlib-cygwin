/* With CYGWIN=glob:ignorecase, brackets still distinguish case. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <windows.h>
#include <wchar.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      int ok = argc == 3 && !strcmp (argv[2], "Abc.txt");
      printf ("%s: %s became \"%s\"; expected: \"Abc.txt\"\n", ok ? "ok" : "BUG",
	      argv[1], argc > 2 ? argv[2] : "");
      return 0;
    }
  char dir[] = "globXXXXXX";
  mkdtemp (dir);
  chdir (dir);
  close (open ("Abc.txt", O_CREAT | O_RDWR, 0666));
  static wchar_t self[32768];
  GetModuleFileNameW (NULL, self, 32768);
  SetEnvironmentVariableW (L"CYGWIN", L"glob:ignorecase");
  const wchar_t *cmds[] = { L"ignorecase \"a*\" a*", L"ignorecase \"[a]*\" [a]*",
    L"ignorecase \"[[:lower:]]*\" [[:lower:]]*" };
  for (int i = 0; i < 2; i++)
    {
      STARTUPINFOW si = { .cb = sizeof si };
      PROCESS_INFORMATION pi;
      wchar_t cmd[100];
      wcscpy (cmd, cmds[i]);
      if (!CreateProcessW (self, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
	printf ("CreateProcessW: error %lu\n", GetLastError ());
      else
	WaitForSingleObject (pi.hProcess, 10000);
    }
  unlink ("Abc.txt");
  chdir ("..");
  rmdir (dir);
  return 0;
}
