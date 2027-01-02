/* glob() doesn't find files whose names aren't valid in the charset, such as
   those of an old archive with Latin-1 names. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <glob.h>
#include <locale.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  char dir[] = "globXXXXXX";
  mkdtemp (dir);
  chdir (dir);
  close (open ("gr\xfc\xdf" "e.txt", O_CREAT | O_RDWR, 0666));
  close (open ("x.txt", O_CREAT | O_RDWR, 0666));
  int n = 0, same = 0;
  DIR *d = opendir (".");
  struct dirent *de;
  while ((de = readdir (d)))
    if (de->d_name[0] != '.')
      {
	n++;
	same += !strcmp (de->d_name, "gr\xfc\xdf" "e.txt");
      }
  closedir (d);
  glob_t g;
  int ret = glob ("*.txt", 0, NULL, &g);
  printf ("%s: glob (\"*.txt\") returned %d and %zu names; expected: 0 and 2; "
	  "readdir () finds %d, one of which is \"gr\\xfc\\xdf" "e.txt\": %d\n",
	  !ret && g.gl_pathc == 2 ? "ok" : "BUG", ret, ret ? 0 : g.gl_pathc, n, same);
  unlink ("gr\xfc\xdf" "e.txt");
  unlink ("x.txt");
  chdir ("..");
  rmdir (dir);
  return 0;
}
