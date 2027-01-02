/* pathconf() fails with ENOENT for every invalid path. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
static void test (const char *path, int expected)
{
  errno = 0;
  long r = pathconf (path, _PC_NAME_MAX);
  printf ("%s: pathconf (\"%s\") returned %ld, %s, ", errno == expected ? "ok" : "BUG", path, r, strerror (errno));
  printf ("expected %s\n", strerror (expected));
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("pc.file", O_CREAT | O_RDWR, 0644)); symlink ("pc.loop", "pc.loop");
  test ("pc.file/x", ENOTDIR);
  test ("pc.loop", ELOOP);
  unlink ("pc.file"); unlink ("pc.loop");
  return 0;
}
