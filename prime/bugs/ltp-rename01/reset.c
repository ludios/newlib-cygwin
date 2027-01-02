/* rename01 renames the file and the directory back at the end of each round.
   If that fails, it calls tst_brkm (TBROK, ...).  But tst_brk() in
   libltp/lib/tst_res.c ignores the error if every test case has already
   reported a result, and the test ends with status 0.  The same happens if
   rename() crashes there, because the signal handler calls tst_brkm(), too.
   Run the real test with a rename() that fails or crashes when renaming back
   in the first of 3 rounds.  The test must fail.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

static const char *broken;
static int calls, crash;

static int
broken_rename (const char *from, const char *to)
{
  calls++;
  if (strncmp (from, broken, strlen (broken)) == 0)
    {
      printf ("(call %d, rename (\"%s\", \"%s\"), %s)\n", calls, from, to,
	      crash ? "crashes" : "fails");
      if (crash)
	*(volatile int *) 8 = 0;
      errno = EACCES;
      return -1;
    }
  return rename (from, to);
}

#define rename broken_rename
#define main rename01_main
#include "/src/winsup/testsuite/winsup.api/ltp/rename01.c"
#undef main

static const char *
run_test (const char *prefix, int with_crash)
{
  int status;
  pid_t pid = fork ();

  if (pid == 0)
    {
      char *args[] = { "rename01", "-i", "3", NULL };
      broken = prefix;
      crash = with_crash;
      rename01_main (3, args);
    }
  waitpid (pid, &status, 0);
  printf ("status of rename01: 0x%x\n\n", status);
  return status ? "fails" : "passes";
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *none = run_test ("nothing", 0),
	     *file = run_test ("./rnfile_", 0),
	     *dir = run_test ("./rndir_", 0),
	     *crashed = run_test ("./rnfile_", 1);
  int bug = *none == 'f' || *file == 'p' || *dir == 'p' || *crashed == 'p';
  printf ("%s: rename01 -i 3 %s with a good rename() (expected: passes), %s if "
	  "renaming the file back fails (expected: fails), %s if renaming the "
	  "directory back fails (expected: fails), and %s if it crashes "
	  "(expected: fails)\n", bug ? "BUG" : "ok", none, file, dir, crashed);
  return 0;
}
