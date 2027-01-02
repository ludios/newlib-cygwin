/* st_size of the links below /dev/disk/by-* is 0, not the length of the
   target. */
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DIR *dir = opendir ("/dev/disk/by-id");
  struct dirent *de;
  while (dir && (de = readdir (dir)))
    {
      char path[1024], target[1024];
      struct stat st;
      if (de->d_name[0] == '.')
	continue;
      snprintf (path, sizeof path, "/dev/disk/by-id/%s", de->d_name);
      lstat (path, &st);
      int len = readlink (path, target, sizeof target);
      if (st.st_size != len)
	printf ("BUG: lstat (\"%s\"): st_size %ld, expected %d, the length of"
		" the target\n", path, (long) st.st_size, len);
      else
	printf ("ok\n");
      break;
    }
  return 0;
}
