/* st_dev of /proc/PID must always be the same.  */
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[64], name[64];
  struct stat st, st2;
  snprintf (dir, sizeof dir, "/proc/%d", getpid ());
  snprintf (name, sizeof name, "/proc/%d/fd/0", getpid ());
  stat (dir, &st);
  lstat (name, &st2);
  stat (dir, &st2);
  printf ("%s: st_dev of %s is %#lx, and after lstat (\"%s\") %#lx, expected the same\n",
	  st.st_dev == st2.st_dev ? "ok" : "BUG", dir, (long) st.st_dev, name, (long) st2.st_dev);
}
