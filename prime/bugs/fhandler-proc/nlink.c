/* st_nlink of /proc must be 2 + the number of its subdirectories.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat st;
  int dirs = 0, pids = 0;
  DIR *d = opendir ("/proc");
  stat ("/proc", &st);
  struct dirent *e;
  while ((e = readdir (d)))
    if (e->d_type == DT_DIR && e->d_name[0] != '.')
      {
	dirs++;
	if (e->d_name[0] >= '0' && e->d_name[0] <= '9')
	  pids++;
	else
	  printf ("%s ", e->d_name);
      }
  printf ("+ %d processes\n", pids);
  printf ("%s: st_nlink of /proc is %d, expected %d\n", st.st_nlink < dirs + 2 ? "BUG" : "ok", (int) st.st_nlink, dirs + 2);
}
