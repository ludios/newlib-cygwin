/* futimesat() with a NULL path only works with directories. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/time.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("fu.file", O_CREAT | O_RDWR, 0644);
  int r = futimesat (fd, NULL, NULL);
  printf ("%s: futimesat (descriptor of a file, NULL, NULL) returned %d, %s, expected 0\n", r ? "BUG" : "ok", r, r ? strerror (errno) : "no error");
  unlink ("fu.file");
  return 0;
}
