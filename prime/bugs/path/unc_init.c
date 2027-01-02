/* \DIR with the working directory on a network share */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/cygwin.h>
#include <windows.h>
static int test (const char *when)
{
  char full[1000], a[1000], *p; 
  GetFullPathNameA ("\\b\\path", 1000, full, NULL);
  DWORD attr = GetFileAttributesA ("\\b\\path"); errno = 0; int r = access ("\\b\\path", F_OK);
  p = realpath ("\\b\\path", a);
  printf ("   %s: cwd %s: Windows: \\b\\path is %s, %s; Cygwin: access: %d, realpath: %s, %s\n", when, getcwd (NULL, 0), full, attr == -1 ? "doesn't exist" : "exists", r, p ? p : "NULL", strerror (errno));
  return attr != -1 && r == -1;
}
int main (int argc, char **argv)
{
  char me[1000], cmd[1200]; int bad;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
      GetModuleFileNameA (NULL, me, 1000); sprintf (cmd, "\"%s\" child", me);
      CreateProcessA (me, cmd, NULL, NULL, TRUE, 0, NULL, "\\\\localhost\\c$\\b", &si, &pi) || printf ("CreateProcess: %lu\n", GetLastError ());
      WaitForSingleObject (pi.hProcess, 10000);
      return 0;
    }
  bad = test ("started by Windows"); chdir ("."); bad |= test ("after chdir()");
  puts (bad ? "BUG: in //localhost/c$/b, Cygwin doesn't find \\b\\path, expected the same file as Windows" : "ok");
  return 0;
}
