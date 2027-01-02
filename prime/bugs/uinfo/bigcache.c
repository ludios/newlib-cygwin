/* A process that has looked up about 14000 groups, or 11500 users, ends with
   a fatal error. The groups here are those of Unix servers (Samba, NFS). */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <grp.h>
#include <sys/mman.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unsigned *n = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  for (int user = 0; user < 2; user++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  for (*n = 1; *n <= 20000; ++*n)
	    if (user ? !getpwuid (0xff000000 + *n) : !getgrgid (0xff000000 + *n))
	      break;
	  _exit (*n <= 20000);
	}
      int st;
      waitpid (pid, &st, 0);
      printf ("%s %s of 20000 %s ended with status %#x at number %u\n", st ? "BUG" : "ok", user ? "getpwuid()" : "getgrgid()", user ? "users" : "groups", st, *n);
    }
  return 0;
}
