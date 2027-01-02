/* `cat &`, then `bg`:  A process in the background must not get the input after SIGCONT either */
#include "pt.h"
int main (void)
{
  int p[2], r[2], st;
  char b[10];
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  if (forkpty (&m, NULL, NULL, NULL) == 0)
    {
      pid_t c = fork ();
      if (c == 0) { setpgid (0, 0); usleep (200000); _exit (read (0, b, sizeof b)); }
      waitpid (c, &st, WUNTRACED);	/* SIGTTIN */
      kill (c, SIGCONT);
      r[0] = -1;
      for (int i = 0; i < 150 && r[0] == -1; i++, usleep (20000))
	if (waitpid (c, &st, WUNTRACED | WNOHANG) == c)
	  r[0] = WIFSTOPPED (st) ? -2 : WEXITSTATUS (st);
      write (p[1], r, sizeof r);
      kill (c, SIGKILL);
      _exit (0);
    }
  sleep (1); write (m, "line\n", 5);
  read (p[0], r, sizeof r);
  if (r[0] >= 0) result (true, "the background process has read %d bytes (expected: gets stopped again)", r[0]);
  else result (r[0] != -2, "the background process %s (expected: gets stopped again)", r[0] == -2 ? "gets stopped again" : "runs");
}
