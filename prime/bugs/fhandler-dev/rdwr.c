/* open ("/dev", O_RDWR) succeeds, with a handle of \Device\Null. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  errno = 0;
  int fd = open ("/dev", O_RDWR);
  if (fd < 0)
    printf ("%s: open (\"/dev\", O_RDWR) failed with \"%s\", expected EISDIR\n",
	    errno == EISDIR ? "ok" : "BUG", strerror (errno));
  else
    {
      char c;
      int res = read (fd, &c, 1);
      printf ("BUG: open (\"/dev\", O_RDWR) = %d and read() = %d, expected EISDIR, as for other directories: open (\"/usr\", O_RDWR) = %d (%s)\n",
	      fd, res, open ("/usr", O_RDWR), strerror (errno));
      DIR *dir = fdopendir (fd);
      int n = 0;
      struct dirent *de;
      errno = 0;
      while (dir && (de = readdir (dir)))
	n++;
      printf ("fdopendir() of it then finds %d entries, errno %s\n", n, strerror (errno));
    }
  return 0;
}
