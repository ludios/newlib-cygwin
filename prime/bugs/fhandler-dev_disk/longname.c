/* A name longer than NAME_MAX below /dev/disk/by-id overflows a buffer on the
   stack of fhandler_dev_disk::init_dev_disk (). */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const int lens[] = { 255, 256, 300, 400, 600, 1000, 3000 };
  int bad = 0;
  for (int i = 0; i < 7; i++)
    {
      char path[4096] = "/dev/disk/by-id/";
      size_t l = strlen (path);
      memset (path + l, 'a', lens[i]);
      path[l + lens[i]] = 0;
      pid_t pid = fork ();
      if (!pid)
	{
	  struct stat st;
	  errno = 0;
	  int r = stat (path, &st);
	  printf ("length %d: stat() = %d, errno %d (%s)\n", lens[i], r, errno,
		  strerror (errno));
	  _exit (0);
	}
      int status;
      waitpid (pid, &status, 0);
      if (status)
	{
	  printf ("length %d: child ended with status 0x%x\n", lens[i], status);
	  bad++;
	}
    }
  if (bad)
    printf ("BUG: stat() of a long name crashed %d times, expected ENAMETOOLONG"
	    " or ENOENT\n", bad);
  else
    printf ("ok\n");
  return 0;
}
