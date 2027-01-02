/* rewinddir() in "/", or another directory that has mount points */
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
int
main (void)
{
  struct stat st;
  struct dirent *e;
  ino_t ino[2] = { 0 };
  setvbuf (stdout, NULL, _IONBF, 0);
  lstat ("/etc", &st);
  DIR *d = opendir ("/");
  for (int i = 0; i < 2; i++)
    {
      while ((e = readdir (d)))
	if (!strcmp (e->d_name, "etc"))
	  ino[i] = e->d_ino;
      rewinddir (d);
    }
  closedir (d);
  printf ("%s: d_ino of /etc is %lx, and after rewinddir() %lx; expected st_ino, %lx, both times\n",
	  ino[0] == st.st_ino && ino[1] == st.st_ino ? "ok" : "BUG",
	  (long) ino[0], (long) ino[1], (long) st.st_ino);
  return 0;
}
