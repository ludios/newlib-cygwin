/* fork() after pthread_spin_init() with PTHREAD_PROCESS_SHARED */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_spinlock_t lock;
  int r = pthread_spin_init (&lock, PTHREAD_PROCESS_SHARED);
  printf ("pthread_spin_init() returned %d\n", r);
  int status = 0;
  pid_t pid = fork ();
  if (!pid)
    _exit (0);
  int e = errno;
  if (pid > 0)
    waitpid (pid, &status, 0);
  printf ("%s: fork() returned %s (%s), the child's status is %#x, expected success\n",
	  pid > 0 && !status ? "ok" : "BUG", pid > 0 ? "a pid" : "-1", pid < 0 ? strerror (e) : "-", status);
  return 0;
}
