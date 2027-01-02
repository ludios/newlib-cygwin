/* acl() fails with ENOENT for each path that it can't resolve. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cygwin/acl.h>

int main ()
{
  static char name[5000];
  const char *p[] = { "aclerrno.f/x", "aclerrno.l", name, NULL };
  struct stat st;

  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("aclerrno.f", O_CREAT | O_RDWR, 0644));
  symlink ("aclerrno.l", "aclerrno.l");
  memset (name, 'a', sizeof name - 1);
  for (int i = 0; i < 4; ++i)
    {
      stat (p[i], &st);
      int want = errno;
      acl (p[i], GETACLCNT, 0, NULL);
      int got = errno;
      printf ("%s: acl(\"%.12s\"): errno %d (expected: %d, as stat())\n", got == want ? "ok" : "BUG", p[i] ?: "NULL", got, want);
    }
  unlink ("aclerrno.f"); unlink ("aclerrno.l");
  return 0;
}
