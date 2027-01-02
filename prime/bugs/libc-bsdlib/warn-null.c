/* err(), errx(), warn(), warnx(), and the v... functions with a format of
   NULL: Linux and the BSDs then print only "PROGRAM: ERROR MESSAGE".  */
#include <err.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static void
check (const char *what, int which, const char *want)
{
  int p[2], st;
  char buf[256];
  pipe (p);
  pid_t pid = fork ();
  if (!pid)
    {
      dup2 (p[1], 2);
      close (p[0]);
      close (p[1]);
      errno = ENOMEM;
      switch (which)
	{
	case 0: err (3, NULL);
	case 1: errx (3, NULL);
	case 2: warn (NULL); _exit (0);
	case 3: warnx (NULL); _exit (0);
	}
    }
  close (p[1]);
  ssize_t n = read (p[0], buf, sizeof buf - 1), m;
  if (n < 0)
    n = 0;
  while ((m = read (p[0], buf + n, sizeof buf - 1 - n)) > 0)
    n += m;
  buf[n] = 0;
  close (p[0]);
  waitpid (pid, &st, 0);
  if (n && buf[n - 1] == '\n')
    buf[n - 1] = 0;
  char *s = strstr (buf, ": ");
  s = s ? s + 2 : buf;
  printf ("%s %s: \"PROGRAM: %s\"; expected \"PROGRAM: %s\"\n",
	  strcmp (s, want) ? "BUG" : "ok", what, s, want);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  check ("err (3, NULL)", 0, "Cannot allocate memory");
  check ("errx (3, NULL)", 1, "");
  check ("warn (NULL)", 2, "Cannot allocate memory");
  check ("warnx (NULL)", 3, "");
  return 0;
}
