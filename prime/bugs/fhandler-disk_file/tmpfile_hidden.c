/* A linked O_TMPFILE file stays hidden and temporary for Windows. */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <windows.h>
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("linked");
  int fd = open (".", O_TMPFILE | O_RDWR, 0600);
  write (fd, "data", 4);
  int res = linkat (fd, "", AT_FDCWD, "linked", AT_EMPTY_PATH);
  close (fd);
  DWORD attr = GetFileAttributesA ("linked");
  unlink ("linked");
  printf ("%s: linkat() = %d, attributes of the new file 0x%x; expected none of FILE_ATTRIBUTE_HIDDEN (2) and FILE_ATTRIBUTE_TEMPORARY (0x100)\n",
	  attr & 0x102 ? "BUG" : "ok", res, attr);
  return 0;
}
