/* pclose() doesn't wait for the child if writing the rest of the buffer fails. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGPIPE, SIG_IGN);
  FILE *f = popen ("exit 3", "w");
  fputs ("x", f);
  sleep (2);
  int r = pclose (f);
  pid_t z = waitpid (-1, NULL, WNOHANG);
  printf ("%s: pclose() returned 0x%x, expected 0x300; afterwards %s zombie, expected no\n", r != 0x300 || z > 0 ? "BUG" : "ok", r, z > 0 ? "there was a" : "no");
  return 0;
}
