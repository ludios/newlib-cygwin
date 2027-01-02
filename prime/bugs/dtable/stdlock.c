/* A lock on a file that a Windows program passes as stdin excludes nobody: Cygwin identifies
   the file by its inode number only if it has opened the file itself. */
#include "start.h"
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/file.h>

int main (int c, char **v)
{
  struct flock l = { .l_type = F_WRLCK };
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c > 2)
    return (v[2][0] == 'p' ? fcntl (0, F_SETLK, &l) : flock (0, LOCK_EX | LOCK_NB)) < 0 ? errno : 0;
  for (int posix = 0; posix < 2; posix++)
    {
      const char *name = posix ? "fcntl (0, F_SETLK, ...)" : "flock (0, LOCK_EX | LOCK_NB)";
      HANDLE h = CreateFileA ("stdlock.txt", GENERIC_READ | GENERIC_WRITE, 7, &sa, CREATE_ALWAYS, 0, NULL);
      int fd = open ("stdlock.txt", O_RDWR);
      int r = posix ? fcntl (fd, F_SETLK, &l) : flock (fd, LOCK_EX | LOCK_NB);
      int e = start (posix ? "child posix" : "child flock", h, GetStdHandle (STD_OUTPUT_HANDLE), GetStdHandle (STD_ERROR_HANDLE));
      printf ("%s: this process locks a file (%d), then %s in another process that gets the file as stdin returns %s, expected %s\n", e == EAGAIN || e == EACCES ? "ok" : "BUG", r, name, e ? strerror (e) : "success", strerror (EAGAIN));
      close (fd);
      CloseHandle (h);
      unlink ("stdlock.txt");
    }
  return 0;
}
