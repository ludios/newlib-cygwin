/* Starts this program again as a Windows program would do it: with a command
   line, and without telling Cygwin's DLL about the parent process. The child
   prints its arguments, each one as [ARGUMENT]. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <windows.h>

#define HUNG 0xbad		/* exit code of a process that hung for 10 s */

static char out[200000];

/* Call this first in main(). */
static void
child (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!getenv ("LAUNCHED"))
    return;
  for (int i = 0; i < argc; i++)
    printf ("[%s]", argv[i]);
  exit (0);
}

/* Returns the exit code of the process, and puts its output into `out'. */
static DWORD
launch (const char *command_line)
{
  static char line[40000], self[MAX_PATH], path[MAX_PATH + 30];
  STARTUPINFOA si = { .cb = sizeof si, .dwFlags = STARTF_USESTDHANDLES };
  PROCESS_INFORMATION pi;
  HANDLE r, w;
  DWORD n, total = 0, code = -1;

  GetModuleFileNameA (NULL, self, sizeof self);
  snprintf (line, sizeof line, "%s", command_line);
  SetEnvironmentVariableA ("LAUNCHED", "1");
  /* PATH is still a POSIX one in Windows' copy of the environment. */
  GetModuleFileNameA (GetModuleHandleA ("cygwin1.dll"), path, MAX_PATH);
  strcpy (strrchr (path, '\\'), ";C:\\windows\\system32");
  SetEnvironmentVariableA ("PATH", path);
  CreatePipe (&r, &w, NULL, 1 << 20);
  SetHandleInformation (w, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
  si.hStdOutput = si.hStdError = w;
  if (!CreateProcessA (self, line, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    {
      printf ("CreateProcess: error %lu\n", GetLastError ());
      exit (1);
    }
  CloseHandle (w);
  for (int i = 0; total < sizeof out - 1; )
    if (!PeekNamedPipe (r, NULL, 0, NULL, &n, NULL))
      break;
    else if (n && ReadFile (r, out + total, sizeof out - 1 - total, &n, NULL))
      total += n;
    else if (++i > 1000)
      {
	TerminateProcess (pi.hProcess, HUNG);
	break;
      }
    else
      Sleep (10);
  out[total] = '\0';
  CloseHandle (r);
  WaitForSingleObject (pi.hProcess, 10000);
  GetExitCodeProcess (pi.hProcess, &code);
  CloseHandle (pi.hProcess);
  CloseHandle (pi.hThread);
  return code;
}

/* Checks what arguments the program gets, with the command line LINE. */
static void
check (const char *line, const char *expected)
{
  DWORD code = launch (line);
  size_t n = strcspn (out, "\n");

  if (n && out[n - 1] == '\r')
    n--;
  printf ("%s: command line: %s -> ",
	  strcmp (out, expected) || code ? "BUG" : "ok", line);
  if (code)
    printf ("exit code 0x%lx, ", code);
  printf ("%.*s, expected %s\n", (int) n, out, expected);
}
