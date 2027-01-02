/* cygcheck -k: the character of a key, and the mode of the console afterwards.
   Runs cygcheck in a new, hidden console, and sends keys to it. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static void
key (HANDLE in, WCHAR c, int down)
{
  INPUT_RECORD r = { .EventType = KEY_EVENT };
  DWORD n;
  r.Event.KeyEvent.bKeyDown = down;
  r.Event.KeyEvent.wRepeatCount = 1;
  r.Event.KeyEvent.uChar.UnicodeChar = c;
  WriteConsoleInputW (in, &r, 1, &n);
}

int
main (int argc, char **argv)
{
  char self[MAX_PATH], command[MAX_PATH + 10], line[300];
  SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
  STARTUPINFOA si = { .cb = sizeof si, .dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES, .wShowWindow = SW_HIDE };
  PROCESS_INFORMATION pi;
  DWORD before, after;

  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)	/* Parent: run this program again in a new console. */
    {
      GetModuleFileNameA (NULL, self, sizeof self);
      snprintf (command, sizeof command, "\"%s\" child", self);
      si.hStdOutput = si.hStdError = CreateFileA ("keys.out", GENERIC_WRITE, 7, &sa, CREATE_ALWAYS, 0, NULL);
      if (!CreateProcessA (self, command, NULL, NULL, TRUE, CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi))
	return printf ("CreateProcess: %lu\n", GetLastError ());
      WaitForSingleObject (pi.hProcess, 15000);
      FILE *f = fopen ("keys.out", "r");
      while (f && fgets (line, sizeof line, f))
	fputs (line, stdout);
      return 0;
    }

  HANDLE in = CreateFileA ("CONIN$", GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL);
  GetConsoleMode (in, &before);
  SetConsoleMode (in, before | ENABLE_PROCESSED_INPUT);
  GetConsoleMode (in, &before);
  si.hStdOutput = CreateFileA ("cygcheck.out", GENERIC_WRITE, 7, &sa, CREATE_ALWAYS, 0, NULL);
  si.hStdError = CreateFileA ("cygcheck.err", GENERIC_WRITE, 7, &sa, CREATE_ALWAYS, 0, NULL);
  strcpy (command, "cygcheck.exe -k");
  if (!CreateProcessA (NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    return printf ("CreateProcess cygcheck: %lu\n", GetLastError ());
  Sleep (1500);
  key (in, L'\r', 0);		/* cygcheck ignores the first one */
  key (in, 0x436, 1);		/* CYRILLIC SMALL LETTER ZHE */
  key (in, 0x436, 0);
  key (in, L'q', 1);
  key (in, L'q', 0);
  if (WaitForSingleObject (pi.hProcess, 8000))
    printf ("cygcheck still runs\n");
  GetConsoleMode (in, &after);

  FILE *f = fopen ("cygcheck.out", "r");
  int n = 0, good = 0;
  while (f && fgets (line, sizeof line, f))
    {
      fputs (line, stdout);
      good |= n++ == 0 && strstr (line, "C: 0x0436") != NULL;
    }
  printf ("%s: cygcheck -k must print C: 0x0436 for U+0436\n", good ? "ok" : "BUG");
  printf ("%s: console mode 0x%lx before cygcheck -k, 0x%lx after it\n",
	  before == after ? "ok" : "BUG", before, after);
  return 0;
}
