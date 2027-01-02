/* stat() of a file that the user may not access, in a directory that the user may not list.  Run without ADMIN=1. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
int main (void)
{
  struct stat s; const char *p = "/cygdrive/c/Windows/System32/config/SAM";
  setvbuf (stdout, NULL, _IONBF, 0);
  memset (&s, 0, sizeof s); errno = 0;
  int r = stat (p, &s);
  printf ("   stat (%s): %d, %s; mode 0%o, ino %llu, blocks %lld, mtime %lld.%09ld\n", p, r, strerror (errno), s.st_mode, (long long) s.st_ino, (long long) s.st_blocks, (long long) s.st_mtim.tv_sec, s.st_mtim.tv_nsec);
  puts (r == 0 && S_ISDIR (s.st_mode) ? "BUG: stat() says that the file is a directory, and returns uninitialized times and sizes, expected EACCES" : "ok");
  return 0;
}
