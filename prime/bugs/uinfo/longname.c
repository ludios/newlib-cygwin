/* If cygserver is running, getpwnam() and getgrnam() copy the name without a
   limit into a structure of about 1 KB on the stack. The program starts cygserver,
   then itself through cmd.exe, because a process tree only uses cygserver if
   it was there when its first process started. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pwd.h>
#include <sys/wait.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      system ("/usr/sbin/cygserver >/dev/null 2>&1 &");
      sleep (4);
      system ("/cygdrive/c/Windows/System32/cmd.exe /c longname.exe 2");
      system ("/usr/sbin/cygserver -S");
      return 0;
    }
  for (int n = 1000; n <= 5000; n += 2000)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  char *name = malloc (n + 1);
	  memset (name, 'A', n);
	  name[n] = 0;
	  _exit (getpwnam (name) ? 1 : 0);
	}
      int st;
      waitpid (pid, &st, 0);
      if (WIFSIGNALED (st))
	printf ("BUG getpwnam (name of %d bytes) died of signal %d, expected NULL\n", n, WTERMSIG (st));
      else
	printf ("ok getpwnam (name of %d bytes)\n", n);
    }
  return 0;
}
