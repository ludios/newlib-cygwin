/* A password of more than 103 characters in ~/.netrc, here even that of another
   host, overflows rexec()'s static buffer tokval[100], and overwrites cfile, the
   pointer to the open file, which is the next variable. What happens then depends
   on the characters, and on how many files the program has open. */
#include "rexecd.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  static const struct { int length; char c; int files; } tests[] =
    { { 103, '1', 0 }, { 104, 'x', 0 }, { 150, 'x', 0 }, { 150, '0', 1 }, { 150, '1', 0 }, { 150, '1', 3 } };
  for (int i = 0; i < sizeof tests / sizeof *tests; i++)
    {
      char text[500], pw[151], got[3000] = "";
      int p[2], st = 0, n = 0;
      memset (pw, tests[i].c, 150); pw[tests[i].length] = 0;
      sprintf (text, "machine other.example.com login u password %s\n"
	       "machine 127.0.0.1 login me password secret\n", pw);
      netrc (text);
      pipe (p);
      pid_t pid = fork ();
      if (!pid)
	{
	  for (n = 0; n < tests[i].files; n++)
	    fopen ("/dev/null", "r");
	  int r = call ("127.0.0.1", NULL, NULL, got, sizeof got);
	  int e = errno;
	  for (n = 0; n < 200; n++) /* crashes or hangs if the heap is broken */
	    free (malloc (n * 20));
	  if (r)
	    sprintf (got, "fails: %s", strerror (e));
	  write (p[1], got, strlen (got));
	  _exit (0);
	}
      close (p[1]);
      for (n = 0; n < 80 && !waitpid (pid, &st, WNOHANG); n++)
	usleep (100000);
      if (n == 80)
	{
	  kill (pid, SIGKILL);
	  strcpy (got, "or the next malloc() hangs");
	}
      else if (st)
	sprintf (got, "crashes with signal %d", WTERMSIG (st));
      else
	got[read (p[0], got, sizeof got - 1)] = 0;
      close (p[0]);
      printf ("%s: other host's password is %d times '%c', %d files open: rexec() %s%s; expected: sends me|secret|cmd\n",
	      strcmp (got, "me|secret|cmd") ? "BUG" : "ok", tests[i].length, tests[i].c, tests[i].files,
	      strchr (got, '|') ? "sends " : "", got);
    }
  clean_up ();
  return 0;
}
