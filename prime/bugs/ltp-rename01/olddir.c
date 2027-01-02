/* rename01 is meant to verify that the old directory is gone after rename().
   But it looks for the old file instead, which the first test case has already
   renamed.  Run the real test with a broken rename(), which leaves the old name
   of a file ("file") or of a directory ("directory") behind.  The test must
   fail with both.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

static int break_dirs;

static int
broken_rename (const char *from, const char *to)
{
  struct stat st;
  int ret = rename (from, to);

  if (ret == 0 && stat (to, &st) == 0 && !!S_ISDIR (st.st_mode) == break_dirs)
    {
      if (break_dirs)
	mkdir (from, 0700);
      else
	close (open (from, O_CREAT | O_WRONLY, 0700));
      if (stat (from, &st) == 0)
	printf ("(rename() left %s behind)\n", from);
    }
  return ret;
}

#define rename broken_rename
#define main rename01_main
#ifdef __CYGWIN__
#include "/src/winsup/testsuite/winsup.api/ltp/rename01.c"
#else
#include "rename01.c"
#endif
#undef main

static int
run_test (int dirs)
{
  int status;
  pid_t pid = fork ();

  if (pid == 0)
    {
      char *args[] = { "rename01", NULL };
      break_dirs = dirs;
      rename01_main (1, args);
    }
  waitpid (pid, &status, 0);
  printf ("status of rename01: 0x%x\n\n", status);
  return status;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int file = run_test (0), dir = run_test (1);
  printf ("%s: rename01 %s if an old file stays (expected: fails), and %s "
	  "if an old directory stays (expected: fails)\n",
	  file && dir ? "ok" : "BUG", file ? "fails" : "passes",
	  dir ? "fails" : "passes");
  return 0;
}
