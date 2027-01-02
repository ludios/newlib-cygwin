/* setservent (0) after setservent (1) closes the DLL's stream, but the DLL
   goes on using it.  The same for setprotoent ().  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/wait.h>

static char *str (struct servent *s)
{
  static char buf[4][100];
  static int i;
  char *b = buf[i++ % 4];
  if (!s)
    return "NULL";
  snprintf (b, 100, "%.40s %d/%.40s", s->s_name, ntohs (s->s_port), s->s_proto);
  return b;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);

  /* 1. setservent (0) must rewind, as it does without setservent (1).  */
  setservent (1);
  char *first = str (getservent ());
  setservent (0);
  char *again = str (getservent ());
  printf ("%s setservent (1); getservent (); setservent (0); getservent () = %s, expected: %s\n",
	  strcmp (first, again) ? "BUG" : "ok", again, first);
  endservent ();

  setprotoent (1);
  int number = getprotoent ()->p_proto;
  setprotoent (0);
  struct protoent *p = getprotoent ();
  printf ("%s setprotoent (1); getprotoent (); setprotoent (0); getprotoent ()->p_proto = %d, expected: %d\n",
	  p && p->p_proto == number ? "ok" : "BUG", p ? p->p_proto : -1, number);
  endprotoent ();

  /* 2. It reads the stream's buffer, which is freed memory.  */
  setservent (1);
  getservent ();
  setservent (0);
  char *blocks[200];
  for (int i = 0; i < 200; i++)
    {
      blocks[i] = malloc (1100);
      for (int j = 0; j < 100; j++)
	memcpy (blocks[i] + 11 * j, "junk 1/tcp\n", 11);
    }
  pid_t pid = fork ();
  if (!pid)
    {
      again = str (getservent ());
      printf ("%s with malloc () in between, getservent () = %s, expected: %s\n",
	      strcmp (first, again) ? "BUG" : "ok", again, first);
      _exit (0);
    }
  int st;
  waitpid (pid, &st, 0);
  if (WIFSIGNALED (st))
    printf ("BUG with malloc () in between, getservent () dies of signal %d\n", WTERMSIG (st));
  endservent ();

  /* 3. getservent () reads a file of the program.  */
  FILE *f = fopen ("mine.txt", "w");
  fprintf (f, "mine 1/tcp\nsecond 2/tcp\n");
  fclose (f);
  setservent (1);
  setservent (0);
  f = fopen ("mine.txt", "r");
  char *s = str (getservent ());
  char line[100] = "";
  fgets (line, sizeof line, f);
  line[strcspn (line, "\n")] = 0;
  printf ("%s getservent () = %s; the program's file then starts with \"%s\", expected: \"mine 1/tcp\"\n",
	  strcmp (line, "mine 1/tcp") ? "BUG" : "ok", s, line);
  fclose (f);
  endservent ();

  /* 4. endservent () closes a file of the program.  */
  setservent (1);
  setservent (0);
  f = fopen ("log.txt", "w");
  fprintf (f, "one\n");
  endservent ();
  errno = 0;
  int r = fprintf (f, "two\n"), r2 = fflush (f);
  printf ("%s after endservent (), fprintf () = %d, fflush () = %d (%s) for the program's own file, expected: 4, 0\n",
	  r == 4 && r2 == 0 ? "ok" : "BUG", r, r2, strerror (errno));
}
