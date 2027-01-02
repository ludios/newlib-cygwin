/* close() must free what posix_getdents() has allocated, and after execve(),
   posix_getdents() must still work.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <malloc.h>
#include <sys/wait.h>

static char buf[65536];

static size_t
used (const char *dir)
{
  size_t before = mallinfo ().uordblks + mallinfo ().hblkhd;
  for (int i = 0; i < 100; i++)
    {
      int fd = open (dir, O_RDONLY);
      if (posix_getdents (fd, buf, sizeof buf, 0) <= 0)
	perror ("posix_getdents");
      close (fd);
    }
  return mallinfo ().uordblks + mallinfo ().hblkhd - before;
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    _exit (posix_getdents (atoi (argv[1]), buf, 1000, 0) > 0 ? 42 : 43);
  const char *dirs[] = { "/", "/proc/sys", "/proc", "/proc/self", "/proc/registry" };
  for (int i = 0; i < 5; i++)
    {
      used (dirs[i]);
      size_t n = used (dirs[i]);
      printf ("%s: 100 times open(), posix_getdents() and close() of %s leak %zu bytes, expected 0\n",
	      n > 1000 ? "BUG" : "ok", dirs[i], n);
      int fd = open (dirs[i], O_RDONLY), status;
      posix_getdents (fd, buf, 1000, 0);
      fcntl (fd, F_SETFD, 0);
      if (!fork ())
	{
	  char arg[10];
	  sprintf (arg, "%d", fd);
	  execl ("/proc/self/exe", argv[0], arg, NULL);
	}
      wait (&status);
      printf ("%s: posix_getdents() of %s after execve(): status %#x, expected 0x2a00\n", status == 0x2a00 ? "ok" : "BUG", dirs[i], status);
      close (fd);
    }
}
