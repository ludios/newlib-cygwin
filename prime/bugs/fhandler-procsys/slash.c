/* readdir() must not return names with a slash.  */
#include "nt.h"

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int n = 0, missing = 0;
  char p[1000], example[300] = "";
  DIR *d = opendir ("/proc/sys/BaseNamedObjects");
  struct dirent *e;
  while ((e = readdir (d)))
    if (strchr (e->d_name, '/'))
      {
	struct stat st;
	sprintf (p, "/proc/sys/BaseNamedObjects/%s", e->d_name);
	if (lstat (p, &st))
	  missing++;
	if (!n++)
	  strcpy (example, e->d_name);
      }
  printf ("%s: readdir() of /proc/sys/BaseNamedObjects returns %d names with a slash, e.g. \"%s\", and lstat() fails for %d of them, expected 0\n", n ? "BUG" : "ok", n, example, missing);
}
