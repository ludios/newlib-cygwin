/* A Windows program passes a serial port as stdin and stdout.  Usage: com COM1|COM2 */
#include "start.h"
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c > 2)
    {
      char b[100]; int f = open ("com.rep", O_WRONLY|O_CREAT|O_TRUNC, 0666);
      int n = readlink ("/proc/self/fd/1", b, 99); b[n<0?0:n] = 0;
      int r = write (1, "abc", 3);
      dprintf (f, "fd 1 is '%s', write (1, \"abc\", 3) returns %d (%s)\n", b, r, r < 0 ? strerror (errno) : "success");
      return 0;
    }
  char *port = c > 1 ? v[1] : "COM1"; char name[20]; sprintf (name, "\\\\.\\%s", port);
  HANDLE h = CreateFileA (name, GENERIC_READ | GENERIC_WRITE, 0, &sa, OPEN_EXISTING, 0, NULL);
  if (h == INVALID_HANDLE_VALUE) { printf ("%s: error %d\n", name, (int) GetLastError ()); return 1; }
  unlink ("com.rep");
  int e = start ("child x", v[2] ? h : NULL, h, GetStdHandle (STD_ERROR_HANDLE));
  CloseHandle (h);
  char b[300] = "the program didn't even start\n"; int f = open ("com.rep", O_RDONLY); if (f >= 0) b[read (f, b, 299)] = 0;
  printf ("%s: stdout is %s, exit code %d: %s", e || !strstr (b, "success") || (strstr (b, "com1") ? strcmp (port, "COM1") : strcmp (port, "COM2")) ? "BUG" : "ok", port, e, b);
  return 0;
}
