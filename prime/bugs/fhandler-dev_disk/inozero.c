/* The inode number of /dev/disk is 0, which means "no entry" or "unknown". */
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat st;
  stat ("/dev/disk", &st);
  unsigned long long dino = 1;
  DIR *dir = opendir ("/dev/disk");
  struct dirent *de;
  while (dir && (de = readdir (dir)))
    if (!strcmp (de->d_name, "."))
      dino = de->d_ino;
  if (!st.st_ino || !dino)
    printf ("BUG: /dev/disk: st_ino %llu, d_ino of \".\" %llu, expected"
	    " something other than 0\n", (unsigned long long) st.st_ino, dino);
  else
    printf ("ok: st_ino %llu, d_ino %llu\n", (unsigned long long) st.st_ino, dino);
  return 0;
}
