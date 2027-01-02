/* Reading /proc/self/mounts must not change what getmntent() has returned. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <mntent.h>

int
main ()
{
  char buf[100], dir[1000];
  setvbuf (stdout, NULL, _IONBF, 0);
  FILE *f = setmntent ("/proc/mounts", "r");
  struct mntent *m = getmntent (f);
  strcpy (dir, m->mnt_dir);
  int fd = open ("/proc/self/mounts", O_RDONLY);
  read (fd, buf, sizeof buf);
  close (fd);
  printf ("%s: mnt_dir is %s, expected %s\n", strcmp (dir, m->mnt_dir) ? "BUG" : "ok", m->mnt_dir, dir);
}
