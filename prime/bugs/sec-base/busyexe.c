/* access (program that runs, W_OK) fails with EBUSY. So "rm" of it fails on a
   terminal, and "mv" over it asks, though unlink() and rename() work. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    return sleep (20);
  char cmd[5000], self[4096];
  ssize_t n = readlink ("/proc/self/exe", self, sizeof self - 1);
  self[n] = 0;
  sprintf (cmd, "cp '%s' busycopy.exe && chmod 755 busycopy.exe", self);
  system (cmd);
  pid_t pid = fork ();
  if (!pid)
    {
      execl ("./busycopy.exe", "busycopy", "child", NULL);
      _exit (1);
    }
  sleep (1);
  errno = 0;
  int r = access ("busycopy.exe", W_OK), e = errno;
  printf ("%s: access (running program with mode 0755, W_OK) returned %d (%s), expected 0\n", r ? "BUG" : "ok", r, strerror (e));
  r = system ("script -qec 'rm busycopy.exe' /dev/null");
  printf ("%s: \"rm busycopy.exe\" on a terminal: exit status %d, expected 0\n", r ? "BUG" : "ok", WEXITSTATUS (r));
  r = unlink ("busycopy.exe"); e = errno;
  printf ("for comparison, unlink () returned %d (%s)\n", r, r ? strerror (e) : "");
  kill (pid, SIGKILL);
  waitpid (pid, NULL, 0);
  return 0;
}
