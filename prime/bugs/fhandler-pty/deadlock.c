/* A key is typed about every 33 ms (autorepeat) while `type big.txt` runs.  The terminal reads 4 KB at a time. */
#include "term.h"
enum { TEXT = 1000000 };
static void
prog (void)
{
  int st; struct termios t;
  tcgetattr (0, &t); t.c_lflag &= ~ECHO; tcsetattr (0, TCSANOW, &t);
  waitpid (cmd ("echo ready& type big.txt"), &st, 0);
  dprintf (1, "\nTHE END\n"); sleep (1);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  FILE *f = fopen ("big.txt", "w");
  for (int i = 0; i < TEXT / 50; i++) fprintf (f, "%048d\r\n", i);
  fclose (f);
  double *at = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t t = fork ();
  if (t == 0)
    {
      pid_t pid = start_term (true, prog);
      talk_ms (10000, "ready");
      for (double key = now (), start = key;;)
	{
	  if (now () > key + 33) { at[0] = now () - start; write (m, "k", 1); at[0] = 0; key = now (); }
	  struct pollfd p = { m, POLLIN };
	  if (poll (&p, 1, 10) != 1) continue;
	  char b[4097];
	  int n = read (m, b, 4096);
	  if (n <= 0) break;
	  b[n] = 0;
	  if (strstr (b, "THE END")) break;
	  usleep (1000);	/* the time to draw it */
	}
      kill (pid, SIGKILL);
      _exit (0);
    }
  int st = wait_ms (t, 25000); usleep (500000);
  bool killed = waitpid (t, NULL, WNOHANG) == t;
  result (st == -1, "the terminal %s (expected: gets to the end)%s", st != -1 ? "gets to the end" : at[0] ? "hangs in write() of a key" : "hangs", st == -1 && !killed ? ", and SIGKILL doesn't end it" : "");
  _exit (0);
}
