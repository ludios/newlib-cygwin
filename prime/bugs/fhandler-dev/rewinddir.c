/* rewinddir() and seekdir() on /dev: the disks (sda, sda1 ...) are missing in
   the second round, because fhandler_dev::rewinddir() doesn't reset drive and
   part. */
#include <stdio.h>
#include <string.h>
#include <dirent.h>

static int
disks (DIR *dir, int *all)
{
  struct dirent *de;
  int n = 0;
  for (*all = 0; (de = readdir (dir)); ++*all)
    n += !strncmp (de->d_name, "sd", 2);
  return n;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DIR *dir = opendir ("/dev");
  int all1, all2, disks1 = disks (dir, &all1);
  rewinddir (dir);
  int disks2 = disks (dir, &all2);
  printf ("%s: first round %d entries (%d sd*), after rewinddir() %d entries (%d sd*), expected the same\n",
	  all1 == all2 ? "ok" : "BUG", all1, disks1, all2, disks2);
  return 0;
}
