#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int seen = 0, tries = 20;
  for (int t = 0; t < tries; t++)
    {
      int status;
      pid_t pid = fork (), res = 0;
      if (!pid) for (;;) pause ();
      usleep (100000);
      kill (pid, SIGSTOP);
      waitpid (pid, &status, WUNTRACED);
      kill (pid, SIGCONT);
      for (int i = 0; i < 100 && !(res = waitpid (pid, &status, WCONTINUED | WNOHANG)); i++) usleep (2000);
      seen += res == pid && WIFCONTINUED (status);
      kill (pid, SIGKILL); waitpid (pid, NULL, 0);
    }
  printf ("%s waitpid (WCONTINUED | WNOHANG) after SIGCONT: saw it %d times of %d\n", seen == tries ? "ok" : "BUG", seen, tries);
  return 0;
}
