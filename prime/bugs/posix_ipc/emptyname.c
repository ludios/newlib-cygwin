/* An empty name must fail with EINVAL or ENOENT. check_path () reads what follows it in
   memory, and copies it to the stack. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static int f0 (const char *n) { return shm_open (n, O_RDWR, 0600); }
static int f1 (const char *n) { return shm_unlink (n); }
static int f2 (const char *n) { return (int) mq_open (n, O_RDWR); }
static int f3 (const char *n) { return mq_unlink (n); }
static int f4 (const char *n) { return sem_open (n, 0) == SEM_FAILED ? -1 : 0; }
static int f5 (const char *n) { return sem_unlink (n); }

int
main (void)
{
  static const struct { const char *name; int (*fn) (const char *); int e; } t[] = {
    { "shm_open", f0, EINVAL }, { "shm_unlink", f1, ENOENT }, { "mq_open", f2, EINVAL },
    { "mq_unlink", f3, EINVAL }, { "sem_open", f4, EINVAL }, { "sem_unlink", f5, ENOENT } };
  static char name[3000];
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 6; i++)
    for (int garbage = 0; garbage < 2; garbage++)
      {
	memset (name + 1, garbage ? 'A' : 0, 2000);
	int status;
	pid_t pid = fork ();
	if (!pid)
	  {
	    errno = 0;
	    int r = t[i].fn (name);
	    _exit (r == -1 ? errno : 127);
	  }
	waitpid (pid, &status, 0);
	if (WIFSIGNALED (status))
	  printf ("BUG: %s(\"\"), followed by %s, ended with signal %d (%s), expected %s\n",
		  t[i].name, garbage ? "other data" : "zeros", WTERMSIG (status), strsignal (WTERMSIG (status)), strerror (t[i].e));
	else
	  printf ("%s: %s(\"\"), followed by %s, failed with %s, expected %s\n",
		  WEXITSTATUS (status) == t[i].e ? "ok" : "BUG", t[i].name,
		  garbage ? "other data" : "zeros", strerror (WEXITSTATUS (status)), strerror (t[i].e));
      }
  return 0;
}
