/* GLOB_ERR does nothing without an errfunc, and errfunc also gets called for
   files that aren't directories. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <glob.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

static int calls, last_errno, retval;
static char last[100];

static int
errfunc (const char *path, int err)
{
  calls++;
  last_errno = err;
  snprintf (last, sizeof last, "%s", path);
  return retval;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "globXXXXXX";
  mkdtemp (dir);
  chdir (dir);
  mkdir ("noperm", 0777);
  close (open ("noperm/x", O_CREAT | O_RDWR, 0666));
  chmod ("noperm", 0);
  glob_t g;
  int ret = glob ("noperm/*", GLOB_ERR, NULL, &g);
  printf ("%s: glob (\"noperm/*\", GLOB_ERR, NULL) returned %d; expected: %d (GLOB_ABORTED)\n",
	  ret == GLOB_ABORTED ? "ok" : "BUG", ret, GLOB_ABORTED);
  ret = glob ("noperm/*", GLOB_ERR, errfunc, &g);
  printf ("%s: with an errfunc, it returned %d; expected: %d; %d calls, %s: %s\n",
	  ret == GLOB_ABORTED ? "ok" : "BUG", ret, GLOB_ABORTED, calls, last, strerror (last_errno));
  chmod ("noperm", 0700);
  unlink ("noperm/x");
  rmdir ("noperm");

  mkdir ("dir", 0777);
  close (open ("dir/x", O_CREAT | O_RDWR, 0666));
  close (open ("a", O_CREAT | O_RDWR, 0666));
  calls = 0;
  ret = glob ("*/*", 0, errfunc, &g);
  printf ("%s: glob (\"*/*\", 0, errfunc) returned %d and called errfunc %d times (%s: %s);"
	  " expected: 0 and no calls\n", ret || calls ? "BUG" : "ok", ret, calls,
	  calls ? last : "-", calls ? strerror (last_errno) : "-");
  calls = 0;
  ret = glob ("*/*", GLOB_ERR, errfunc, &g);
  printf ("%s: glob (\"*/*\", GLOB_ERR, errfunc) returned %d; expected: 0\n",
	  ret ? "BUG" : "ok", ret);
  ret = glob ("*/*", GLOB_ERR, NULL, &g);
  printf ("%s: glob (\"*/*\", GLOB_ERR, NULL) returned %d; expected: 0\n",
	  ret ? "BUG" : "ok", ret);
  calls = 0;
  ret = glob ("nonexistent/*", 0, errfunc, &g);
  printf ("info: glob (\"nonexistent/*\", 0, errfunc) returned %d, %d calls\n", ret, calls);
  unlink ("a");
  unlink ("dir/x");
  rmdir ("dir");
  chdir ("..");
  rmdir (dir);
  return 0;
}
