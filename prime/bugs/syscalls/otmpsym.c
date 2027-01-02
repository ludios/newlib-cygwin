/* open (symlink to a directory, O_TMPFILE | O_EXCL) fails. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("ots.dir", 0755); symlink ("ots.dir", "ots.link");
  int fd = open ("ots.link", O_TMPFILE | O_RDWR | O_EXCL, 0600);
  printf ("%s: open (symlink to a directory, O_TMPFILE | O_RDWR | O_EXCL): %s, expected success\n", fd < 0 ? "BUG" : "ok", fd < 0 ? strerror (errno) : "success");
  close (fd); unlink ("ots.link"); rmdir ("ots.dir");
  return 0;
}
