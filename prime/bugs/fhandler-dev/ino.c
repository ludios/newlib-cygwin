/* d_ino of /dev/fd, stdin, stdout and stderr is the same for all four, and not
   the st_ino of lstat(). */
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DIR *dir = opendir ("/dev");
  struct dirent *de;
  int wrong = 0;
  while ((de = readdir (dir)))
    {
      char path[300];
      struct stat st, dev;
      snprintf (path, sizeof path, "/dev/%s", de->d_name);
      stat ("/dev", &dev);
      /* Not for mount points.  st_ino of /dev/disk is 0, which is another bug. */
      if (!lstat (path, &st) && st.st_ino && st.st_dev == dev.st_dev
	  && st.st_ino != de->d_ino)
	{
	  printf ("%s: d_ino %#llx, st_ino %#llx\n", path,
		  (long long) de->d_ino, (long long) st.st_ino);
	  wrong++;
	}
    }
  printf ("%s: %d entries with a wrong d_ino, expected 0\n", wrong ? "BUG" : "ok", wrong);
  return 0;
}
