/* rewinddir () must look at the directory again, as opendir () does, but the
   table from opendir () stays.

   The labels come from the environment variable DD_LABELS, which only a changed
   DLL looks at (see labels.diff). With the real one, change the label of a
   volume, or plug in a disk, before rewinddir (). */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setenv ("DD_LABELS", "0.1=OLD", 1);
  DIR *dir = opendir ("/dev/disk/by-label");
  setenv ("DD_LABELS", "0.1=NEW", 1);
  rewinddir (dir);
  struct dirent *de;
  int found = 0;
  while ((de = readdir (dir)))
    if (!strcmp (de->d_name, "OLD"))
      found = 1;
    else if (!strcmp (de->d_name, "NEW"))
      found = 2;
  if (found != 2)
    printf ("BUG: after rewinddir (), readdir () returns %s, expected NEW\n",
	    found ? "OLD" : "no label");
  else
    printf ("ok\n");
  return 0;
}
