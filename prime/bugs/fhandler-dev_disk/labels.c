/* If two volumes have the same label, they get "#0" and "#1" appended, but the
   table isn't sorted again. So bsearch() doesn't find other labels that begin
   with the same text, followed by a space or a '!'.

   The labels come from the environment variable DD_LABELS, which only a changed
   DLL looks at (see labels.diff). With the real one, give three volumes the
   labels DATA, DATA and DATA 2. */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void
list (void)
{
  DIR *dir = opendir ("/dev/disk/by-label");
  struct dirent *de;
  int bad = 0;
  char path[1024], missing[1024] = "";
  while (dir && (de = readdir (dir)))
    {
      if (de->d_name[0] == '.')
	continue;
      struct stat st;
      snprintf (path, sizeof path, "/dev/disk/by-label/%s", de->d_name);
      errno = 0;
      int r = lstat (path, &st);
      printf ("readdir(): '%s', lstat(): %d %s\n", de->d_name, r,
	      strerror (errno));
      if (r)
	{
	  bad++;
	  strcpy (missing, de->d_name);
	}
    }
  if (dir)
    closedir (dir);
  if (bad)
    printf ("BUG: readdir() lists '%s', but lstat() fails, expected success\n",
	    missing);
  else
    printf ("ok\n");
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setenv ("DD_LABELS", "0.1=DATA;0.3=DATA 2;1.1=OTHER", 1);
  list ();
  setenv ("DD_LABELS", "0.1=DATA;0.3=DATA;1.1=DATA 2", 1);
  list ();
  return 0;
}
