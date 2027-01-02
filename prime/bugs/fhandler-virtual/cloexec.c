/* posix_getdents() must not change the FD_CLOEXEC flag of the descriptor. */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *const dirs[] = { "/proc", "/tmp" };
  static char buf[65536];
  for (int i = 0; i < 2; i++)
    {
      int fd = open (dirs[i], O_RDONLY | O_DIRECTORY), before = fcntl (fd, F_GETFD);
#ifdef __linux__
      getdents64 (fd, buf, sizeof buf);
#else
      posix_getdents (fd, buf, sizeof buf, 0);
#endif
      int after = fcntl (fd, F_GETFD);
      printf ("%s: %s: FD_CLOEXEC is %d before posix_getdents(), %d afterwards\n", before == after ? "ok" : "BUG", dirs[i], before, after);
    }
  return 0;
}
