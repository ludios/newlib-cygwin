/* If a process has too many children, spawnv() must not leave a process behind. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <process.h>
#include <sys/wait.h>
#include <sys/cygwin.h>
#include <windows.h>
#include <tlhelp32.h>
static int alive (DWORD *last)
{
  int n = 0;
  HANDLE s = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
  PROCESSENTRY32 e = { sizeof e };
  for (BOOL b = Process32First (s, &e); b; b = Process32Next (s, &e))
    if (e.th32ParentProcessID == GetCurrentProcessId () && !strcasecmp (e.szExeFile, "true.exe"))
      n++, *last = e.th32ProcessID;
  CloseHandle (s);
  return n;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *av[] = { "true", NULL };
  int n = 0, r, failed = 0, e = 0; DWORD last = 0;
  time_t t = time (0);
  while (failed < 3 && n < 6000)
    if ((r = spawnv (_P_NOWAIT, "/bin/true", av)) > 0) n++; else failed++, e = errno;
  printf ("%d children, then %d calls failed: %s (%ld s)\n", n, failed, strerror (e), (long) (time (0) - t));
  while (waitpid (-1, 0, 0) > 0 || errno == EINTR);
  sleep (3);
  int a = alive (&last);
  printf ("%s %d programs still exist after all children were reaped (expected 0)\n", a ? "BUG" : "ok ", a);
  return 0;
}
