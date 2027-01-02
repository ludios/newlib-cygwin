/* A WSL symlink whose target has more than 8000 characters (Windows allows 16372) overflows
   the buffer into which check_reparse_point_target() converts it.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/cygwin.h>
#include <windows.h>
#include <winioctl.h>
static int heaps_ok (const char *when)
{
  HANDLE h[64]; int ok = 1, n = GetProcessHeaps (64, h);
  for (int i = 0; i < n; i++) if (!HeapValidate (h[i], HEAP_NO_SERIALIZE, NULL)) ok = 0, printf ("   heap %d of %d is corrupt %s\n", i, n, when);
  return ok;
}
int main (int argc, char **argv)
{
  static char b[16384]; int len = argc > 1 ? atoi (argv[1]) : 16372, st, t; DWORD n;
  setvbuf (stdout, NULL, _IONBF, 0);
  *(DWORD *) b = 0xa000001d; *(WORD *) (b + 4) = len + 4; *(DWORD *) (b + 8) = 2; memset (b + 12, 'A', len);
  DeleteFileA ("longlx");
  HANDLE h = CreateFileA ("longlx", GENERIC_ALL, 7, NULL, CREATE_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
  if (!DeviceIoControl (h, FSCTL_SET_REPARSE_POINT, b, len + 12, NULL, 0, &n, NULL)) printf ("set: %lu\n", GetLastError ());
  CloseHandle (h);
  int pid = fork ();
  if (!pid)
    {
      struct stat s; stat ("/", &s); int before = heaps_ok ("before"); errno = 0;
      int r = lstat ("longlx", &s);
      printf ("   lstat: %d, %s\n", r, strerror (errno));
      _exit (before && !heaps_ok ("after lstat()") ? 77 : 0);
    }
  DWORD code = 0; HANDLE p = OpenProcess (PROCESS_QUERY_INFORMATION | PROCESS_TERMINATE, 0, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid));
  for (t = 0; t < 100 && waitpid (-1, &st, WNOHANG) == 0; t++) usleep (100000);
  if (t == 100) printf ("BUG: lstat() of a long WSL symlink hangs\n"), TerminateProcess (p, 1);
  else if (GetExitCodeProcess (p, &code) && code == 0xc0000374)
    printf ("BUG: lstat() of a WSL symlink with a target of %d characters corrupts the heap: Windows ends the process (STATUS_HEAP_CORRUPTION), expected no overflow\n", len);
  else if (WIFEXITED (st) && WEXITSTATUS (st) == 77) printf ("BUG: lstat() of a WSL symlink with a target of %d characters corrupts the heap, expected ENAMETOOLONG or a cut target\n", len);
  else if (st) printf ("BUG: lstat() of a WSL symlink with a target of %d characters ended the process with status 0x%x (0x%lx), expected 0\n", len, st, code);
  else puts ("ok");
  DeleteFileA ("longlx");
  return 0;
}
