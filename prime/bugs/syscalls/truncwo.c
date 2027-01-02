/* truncate() needs the permission to read the file, too. Run it without ADMIN=1. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("tw.file");
  int fd = open ("tw.file", O_CREAT | O_RDWR, 0644);
  write (fd, "data", 4); close (fd); chmod ("tw.file", 0200);
  fd = open ("tw.file", O_RDONLY);
  if (fd >= 0) { puts ("skipped: can read a file with mode 0200"); return 1; }
  fd = open ("tw.file", O_WRONLY);
  if (fd < 0) { perror ("open"); return 1; }
  close (fd);
  int r = truncate ("tw.file", 1);
  printf ("%s: truncate() of a file with mode 0200: %d, %s, expected 0\n", r ? "BUG" : "ok", r, r ? strerror (errno) : "no error");
  unlink ("tw.file");
  return 0;
}
