/* A Windows program passes one handle as stdin and stdout.  Closing descriptor 0 then closes
   the handle of descriptor 1, too, and the next open () gets the same value. */
#include "start.h"
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

static int size (const char *name)
{
  HANDLE h = CreateFileA (name, GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL);
  int n = GetFileSize (h, NULL);
  CloseHandle (h);
  return n;
}
int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c > 1)
    {
      close (0);
      open ("same-other.txt", O_RDWR | O_CREAT | O_TRUNC, 0666);
      return write (1, "for stdout\n", 11) == 11 ? 0 : errno;
    }
  HANDLE h = CreateFileA ("same-out.txt", GENERIC_READ | GENERIC_WRITE, 7, &sa, CREATE_ALWAYS, 0, NULL);
  int e = start ("child", h, h, h);
  CloseHandle (h);
  int out = size ("same-out.txt"), other = size ("same-other.txt");
  printf ("%s: write (1, ...) returned %s; the file of stdout has %d bytes, expected 11; another file has %d bytes, expected 0\n", out == 11 && !other ? "ok" : "BUG", e ? strerror (e) : "success", out, other);
  unlink ("same-out.txt"); unlink ("same-other.txt");
  return 0;
}
