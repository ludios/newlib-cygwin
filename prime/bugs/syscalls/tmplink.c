/* A file made with O_TMPFILE and linkat() stays hidden and "temporary" for Windows. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <windows.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int t = 0; t < 3; t++)
    {
      unlink ("tl.new");
      int fd = open (".", O_TMPFILE | O_RDWR, 0666), r;
      if (t < 2) write (fd, "abc", 3);
      if (t)
	r = linkat (fd, "", AT_FDCWD, "tl.new", AT_EMPTY_PATH);
      else
	{
	  char b[50]; sprintf (b, "/proc/self/fd/%d", fd);
	  r = linkat (AT_FDCWD, b, AT_FDCWD, "tl.new", AT_SYMLINK_FOLLOW);
	}
      if (r) { perror ("linkat"); continue; }
      DWORD a = GetFileAttributesA ("tl.new");
      close (fd);
      DWORD a2 = GetFileAttributesA ("tl.new");
      WIN32_FIND_DATAA fdt; HANDLE h = FindFirstFileA ("tl.new", &fdt); FindClose (h);
      printf ("%s: after linkat (%s), the attributes are 0x%lx, after close() 0x%lx, dir entry 0x%lx, expected no 0x2 (hidden) and 0x100 (temporary)\n", a2 & 0x102 ? "BUG" : "ok", t ? "fd, \"\", AT_EMPTY_PATH" : "/proc/self/fd/N, AT_SYMLINK_FOLLOW", a, a2, fdt.dwFileAttributes);
    }
  unlink ("tl.new");
  return 0;
}
