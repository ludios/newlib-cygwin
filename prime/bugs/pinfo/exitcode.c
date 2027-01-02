// A native Windows program that ends with exit (-1) has the exit status 255, not 127.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *codes[] = { "3", "255", "256", "-1", "-2", NULL };
  for (int i = 0; codes[i]; i++)
    {
      int status;
      pid_t pid = fork ();
      if (!pid)
	{
	  execl ("/cygdrive/c/Windows/System32/cmd.exe", "cmd", "/d", "/c", "exit", codes[i], NULL);
	  _exit (99);
	}
      waitpid (pid, &status, 0);
      int want = atoi (codes[i]) & 0xff;
      printf ("%s exit %s (%#x): WIFEXITED %d, WEXITSTATUS %d, WTERMSIG %d; expected %d\n",
	      WIFEXITED (status) && WEXITSTATUS (status) == want ? "ok" : "BUG", codes[i], atoi (codes[i]),
	      WIFEXITED (status), WEXITSTATUS (status), WTERMSIG (status), want);
    }
  return 0;
}
