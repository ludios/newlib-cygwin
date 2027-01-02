/* getpwnam() and getgrnam() use uninitialized stack memory as a SID for a few
   names. Before, the program fills its stack with some byte. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <alloca.h>
#include <grp.h>
#include <pwd.h>
#include <sys/wait.h>
static void __attribute__ ((noinline)) dirty (int c)
{
  volatile char *b = alloca (60000);
  for (int i = 0; i < 60000; i++)
    b[i] = c;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int bytes[] = { 1, 0xff };
  for (int i = 0; i < 4; i++)
    {
      int c = bytes[i & 1];
      pid_t pid = fork ();
      if (!pid)
	{
	  if (i < 2)
	    {
	      dirty (c);
	      struct passwd *pw = getpwnam ("WORKGROUP+User(5)");
	      if (pw)
		printf ("BUG getpwnam (\"WORKGROUP+User(5)\") with %#x on the stack: %s, uid %u, %s, expected NULL\n", c, pw->pw_name, pw->pw_uid, pw->pw_gecos);
	      else
		printf ("ok getpwnam\n");
	    }
	  else
	    {
	      getpwnam ("CurrentSession");
	      dirty (c);
	      struct group *gr = getgrnam ("AzureAD+Group");
	      if (gr)
		printf ("BUG getgrnam (\"AzureAD+Group\") with %#x on the stack: %s, gid %u, %s, expected NULL\n", c, gr->gr_name, gr->gr_gid, gr->gr_passwd);
	      else
		printf ("ok getgrnam\n");
	    }
	  _exit (0);
	}
      int st;
      waitpid (pid, &st, 0);
      if (WIFSIGNALED (st))
	printf ("BUG %s with %#x on the stack died of signal %d, expected NULL\n", i < 2 ? "getpwnam (\"WORKGROUP+User(5)\")" : "getgrnam (\"AzureAD+Group\")", c, WTERMSIG (st));
    }
  return 0;
}
