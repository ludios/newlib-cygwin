/* A Windows program starts a Cygwin one whose stdout was opened with FILE_APPEND_DATA,
   as node (fs.openSync (name, "a")), Go (os.O_APPEND) and Rust (append (true)) do it. */
#include "start.h"
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c > 1)
    return write (1, "hello\n", 6) == 6 ? 0 : errno;
  HANDLE h = CreateFileA ("append.txt", FILE_GENERIC_WRITE & ~FILE_WRITE_DATA, 7, &sa, CREATE_ALWAYS, 0, NULL);
  DWORD n;
  WriteFile (h, "first\n", 6, &n, NULL);
  int e = start ("child", NULL, h, h);
  printf ("%s: write (1, \"hello\\n\", 6) fails with errno %d (%s), expected 0; the file has %d bytes, expected 12\n", e ? "BUG" : "ok", e, strerror (e), (int) GetFileSize (h, NULL));
  CloseHandle (h);
  unlink ("append.txt");
  return 0;
}
