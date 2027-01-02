/* GLOB_TILDE doesn't work if the home directory has characters that aren't
   ASCII. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <glob.h>
#include <locale.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

static void
test (const char *locale, const char *home)
{
  setlocale (LC_ALL, locale);
  setenv ("HOME", home, 1);
  char file[1000];
  snprintf (file, sizeof file, "%s/x", home);
  glob_t g;
  int ret = glob ("~/x", GLOB_TILDE, NULL, &g);
  printf ("%s: %s: glob (\"~/x\", GLOB_TILDE) returned %d and \"%s\"; expected: 0 and \"%s\"\n",
	  !ret && !strcmp (g.gl_pathv[0], file) ? "ok" : "BUG", locale, ret,
	  ret ? "" : g.gl_pathv[0], file);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "/tmp/globXXXXXX", home[100], file[100];
  mkdtemp (dir);
  snprintf (home, sizeof home, "%s/J\xc3\xbcrgen", dir);
  snprintf (file, sizeof file, "%s/x", home);
  mkdir (home, 0777);
  close (open (file, O_CREAT | O_RDWR, 0666));
  test ("C.UTF-8", home);
  test ("C", home);
  unlink (file);
  rmdir (home);
  close (open ((snprintf (file, sizeof file, "%s/x", dir), file), O_CREAT | O_RDWR, 0666));
  test ("C.UTF-8", dir);
  unlink (file);
  rmdir (dir);
  return 0;
}
