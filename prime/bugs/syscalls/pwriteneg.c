/* pwrite() with a negative offset appends to the file. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat st;
  int fd = open ("pw.file", O_CREAT | O_RDWR | O_TRUNC, 0644); write (fd, "data", 4);
  errno = 0; int r = pwrite (fd, "x", 1, -1), e = errno; fstat (fd, &st);
  printf ("%s: pwrite (fd, \"x\", 1, -1) returned %d, %s, and the file has %ld bytes, expected -1, ", r == -1 && e == EINVAL ? "ok" : "BUG", r, strerror (e), (long) st.st_size); printf ("%s, 4 bytes\n", strerror (EINVAL));
  unlink ("pw.file");
  return 0;
}
