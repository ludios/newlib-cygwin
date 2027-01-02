/* rmdir() leaks a handle on FAT32 and on network shares, if the directory only contains a file that waits for its deletion. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <windows.h>
static long handles (void) { DWORD n; GetProcessHandleCount (GetCurrentProcess (), &n); return n; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/cygdrive/f/syscalls", 0755); mkdir ("/cygdrive/f/syscalls/rl", 0755);
  HANDLE h = CreateFileA ("F:\\syscalls\\rl\\x", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, CREATE_ALWAYS, 0, NULL);
  DeleteFileA ("F:\\syscalls\\rl\\x");
  rmdir ("/cygdrive/f/syscalls/rl");
  long before = handles ();
  for (int i = 0; i < 5; i++) rmdir ("/cygdrive/f/syscalls/rl");
  long after = handles ();
  printf ("%s: 5 times rmdir(), which fails with \"%s\", left %ld more handles open, expected 0\n", after - before >= 5 ? "BUG" : "ok", strerror (errno), after - before);
  CloseHandle (h); rmdir ("/cygdrive/f/syscalls/rl"); rmdir ("/cygdrive/f/syscalls");
  return 0;
}
