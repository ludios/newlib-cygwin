#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
/* A child waits in read() and gets stopped, as with Ctrl+Z.  Another one reads. */
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], st; char c; pipe (p);
  pid_t a = fork (); if (!a) { read (p[0], &c, 1); _exit (0); }
  usleep (500000);
  kill (a, SIGSTOP); usleep (300000);
  write (p[1], "abc", 3);
  pid_t b = fork (); if (!b) { alarm (5); _exit (read (p[0], &c, 1) == 1 ? 0 : 1); }
  waitpid (b, &st, 0);
  printf ("%s while another process is stopped in read(), read() %s; expected: returns 1 at once\n", st ? "BUG" : "ok", WIFSIGNALED (st) ? "didn't return within 5 s" : st ? "failed" : "returned 1");
  kill (a, SIGKILL); kill (a, SIGCONT); waitpid (a, &st, 0);
}
