/* Two lists of mounts that are read at the same time share one position. */
#include <stdio.h>
#include <string.h>
#include <mntent.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  FILE *f = setmntent (MOUNTED, "r"), *g;
  struct mntent *m;
  int total = 0, n = 0;
  while (getmntent (f))
    total++;
  m = getmntent (f);
  printf ("%s getmntent() after the end: %s, expected NULL\n", m ? "BUG" : "ok",
          m ? m->mnt_dir : "NULL");
  endmntent (f);
  f = setmntent (MOUNTED, "r");
  while (getmntent (f) && ++n < 100 * total)
    {
      g = setmntent (MOUNTED, "r");
      while (getmntent (g))
        ;
      endmntent (g);
    }
  endmntent (f);
  printf ("%s outer loop ran %d times, expected %d\n", n == total ? "ok" : "BUG", n, total);
  return 0;
}
