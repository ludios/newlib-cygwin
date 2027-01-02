/* fsync() of a descriptor that was opened with O_RDONLY fails. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("fs.file", O_CREAT | O_RDWR, 0644));
  int fd = open ("fs.file", O_RDONLY);
  int r = fsync (fd);
  printf ("%s: fsync() of a file opened with O_RDONLY returned %d, %s, expected 0\n", r ? "BUG" : "ok", r, r ? strerror (errno) : "no error");
  unlink ("fs.file");
  return 0;
}
