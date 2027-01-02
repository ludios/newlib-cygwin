/* pclose() crashes if the descriptor of the stream has been closed. */
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid) { FILE *f = popen ("exit 0", "r"); close (fileno (f)); _exit (pclose (f) == -1 ? 0 : 1); }
  int s; waitpid (pid, &s, 0);
  printf ("%s: pclose() after close (fileno (f)): the process ended with status 0x%x, expected -1 from pclose()\n", WIFSIGNALED (s) ? "BUG" : "ok", s);
  return 0;
}
