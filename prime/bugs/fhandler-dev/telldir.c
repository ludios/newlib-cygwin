/* telldir() on /dev returns the same position after each disk, because
   fhandler_dev::readdir() doesn't count them in dir->__d_position. So seekdir()
   can't go back there. */
#include <stdio.h>
#include <string.h>
#include <dirent.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DIR *dir = opendir ("/dev");
  struct dirent *de;
  int n = 0, same = 0, wrong = 0;
  char names[200][64];
  long pos[201];
  pos[0] = telldir (dir);
  while (n < 200 && (de = readdir (dir)))
    {
      snprintf (names[n], sizeof names[n], "%s", de->d_name);
      pos[++n] = telldir (dir);
      if (pos[n] == pos[n - 1])
	same++;
    }
  closedir (dir);
  /* A new DIR for each position, so that this doesn't depend on rewinddir(). */
  for (int i = 0; i < n; i++)
    {
      dir = opendir ("/dev");
      seekdir (dir, pos[i]);
      /* seekdir() calls rewinddir() first, but nothing of the disks has been
	 read yet, so that does no harm here. */
      de = readdir (dir);
      if (!de || strcmp (de->d_name, names[i]))
	{
	  if (!wrong++)
	    printf ("seekdir (%ld) before %s: readdir() returned %s\n", pos[i],
		    names[i], de ? de->d_name : "NULL");
	}
      closedir (dir);
    }
  printf ("%s: %d of %d entries have the same telldir() as the one before, seekdir() leads to a wrong entry for %d, expected 0 and 0\n",
	  same || wrong ? "BUG" : "ok", same, n, wrong);
  return 0;
}
