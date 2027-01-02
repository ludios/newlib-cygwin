/* readdir () in /dev/disk and /dev/disk/by-* returns other inode numbers than
   lstat ().  /proc is only there for comparison. */
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *const dirs[] = { "/proc", "/dev/disk", "/dev/disk/by-id" };
  int bad[3] = { 0 }, all[3] = { 0 };
  for (int i = 0; i < 3; i++)
    {
      DIR *dir = opendir (dirs[i]);
      struct dirent *de;
      while (dir && (de = readdir (dir)))
	{
	  struct stat st;
	  if (de->d_name[0] == '.'
	      || fstatat (dirfd (dir), de->d_name, &st, AT_SYMLINK_NOFOLLOW))
	    continue;
	  all[i]++;
	  if (de->d_ino != st.st_ino && !bad[i]++)
	    printf ("%s/%s: d_ino %llu, st_ino %llu\n", dirs[i], de->d_name,
		    (unsigned long long) de->d_ino,
		    (unsigned long long) st.st_ino);
	}
      if (dir)
	closedir (dir);
      printf ("%s: %d of %d entries differ\n", dirs[i], bad[i], all[i]);
    }
  if (bad[1] + bad[2])
    printf ("BUG: d_ino != st_ino for %d of %d entries below /dev/disk,"
	    " expected 0\n", bad[1] + bad[2], all[1] + all[2]);
  else
    printf ("ok\n");
  return 0;
}
