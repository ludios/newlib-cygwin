/* After seeking past the end of the directory, readdir () reads behind the
   allocated table, and copies what it finds there, whatever its length. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef __CYGWIN__
# include <sys/syscall.h>
# define posix_getdents(fd, buf, n, flags) syscall (SYS_getdents64, fd, buf, n)
# define D_NAME 19
#else
# define D_NAME offsetof (struct dirent, d_name)
#endif
#include <stddef.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static _Alignas (16) char buf[100000];
  int bad = 0;
  for (int past = 0; past < 3000; past = past * 2 + 1)
    {
      int fd = open ("/dev/disk/by-id", O_RDONLY | O_DIRECTORY);
      while (posix_getdents (fd, buf, sizeof buf, 0) > 0)
	;
      /* The program uses some memory of its own. */
      for (int i = 0; i < 100; i++)
	memset (malloc (3000), 'x', 3000);
      off_t end = lseek (fd, 0, SEEK_CUR);
      off_t pos = lseek (fd, end + past, SEEK_SET);
      errno = 0;
      long n = posix_getdents (fd, buf, sizeof buf, 0);
      if (n || errno)
	{
	  bad++;
	  printf ("%d past the end: posix_getdents () = %ld, errno %d", past, n,
		  errno);
	  if (n > 0)
	    printf (", first name '%.20s', length %d", buf + D_NAME,
		    (int) strlen (buf + D_NAME));
	  printf ("\n");
	}
      close (fd);
    }
  if (bad)
    printf ("BUG: %d reads behind the end of the directory returned garbage or"
	    " EFAULT, expected 0 each time\n", bad);
  else
    printf ("ok\n");
  return 0;
}
