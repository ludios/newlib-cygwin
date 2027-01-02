/* Runs the unchanged execlp01.c (or another test, with -DSOURCE) while the
   program that it wants to execute is missing, as in the minimal Cygwin that
   "make check" uses, so that execlp() fails.  The test should fail then.

   Needs parse_opts.c tst_res.c tst_sig.c tst_tmpdir.c rmobj.c of libltp.  */

#ifndef SOURCE
#define SOURCE "execlp01.c"
#endif

#define main test_main
#include SOURCE
#undef main

static int
exit_status (void (*function) (void))
{
  int child_status = -1;
  pid_t child = fork ();
  if (!child)
    {
      function ();
      _exit (99);
    }
  waitpid (child, &child_status, 0);
  return WIFEXITED (child_status) ? WEXITSTATUS (child_status) : -1;
}

static void
try_execlp (void)
{
  execlp ("/usr/bin/test", "/usr/bin/test", NULL);
  _exit (100 + errno);
}

static void
run_test (void)
{
  char *args[] = { "test", NULL };
  test_main (1, args);
  exit (98);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  /* Only affects this private Cygwin.  */
  if (rename ("/usr/bin/test.exe", "/usr/bin/test-away.exe"))
    perror ("rename");
  int missing = exit_status (try_execlp);
  int result = exit_status (run_test);
  if (rename ("/usr/bin/test-away.exe", "/usr/bin/test.exe"))
    perror ("rename back");
  if (missing != 100 + ENOENT)
    {
      printf ("can't tell: execlp() didn't fail with ENOENT (%d)\n", missing);
      return 2;
    }
  printf ("%s: execlp() failed with ENOENT, and the exit status of %s is %d"
	  " (expected: 1, TFAIL)\n", result ? "ok" : "BUG", SOURCE, result);
  return !result;
}
