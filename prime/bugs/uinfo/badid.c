/* getpwuid() and getgrgid() crash for the ids 4097 and 4099, unless the user is
   an Azure AD or IIS application pool user. */
#include <stdio.h>
#include <unistd.h>
#include <pwd.h>
#include <grp.h>
#include <sys/wait.h>
int main (void)
{
  unsigned ids[] = { 4097, 4099 };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 4; i++)
    {
      unsigned id = ids[i / 2];
      pid_t pid = fork ();
      if (!pid)
	{
	  if (i & 1) getpwuid (id); else getgrgid (id);
	  _exit (0);
	}
      int st;
      waitpid (pid, &st, 0);
      const char *f = i & 1 ? "getpwuid" : "getgrgid";
      if (WIFSIGNALED (st))
	printf ("BUG %s (%u) died of signal %d, expected NULL\n", f, id, WTERMSIG (st));
      else
	printf ("ok %s (%u)\n", f, id);
    }
  return 0;
}
