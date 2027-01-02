/* One thread calls dlopen() and dlclose() in a loop, another one fork(). Then
   fork() often fails with EACCES, and sometimes the child hangs in
   dll_list::alloc() before fork() returns, and the parent waits for it for
   5 minutes, in fork(), where not even SIGKILL ends it. */
#include "dlltest.h"
#include <signal.h>
#include <time.h>
#include <sys/mman.h>

static void *loader (void *arg)
{
  for (;;)
    {
      void *dll = dlopen ("/bin/cygz.dll", RTLD_NOW);
      if (dll) dlclose (dll);
      usleep (1000);
    }
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct { volatile int forks, failed, error; } *count = mmap (NULL, 65536, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  int hangs = 0, killed = 0;
  for (int run = 0; run < 7 && !hangs; ++run)
    {
      pid_t pid = fork ();
      if (pid == 0)
	{
	  pthread_t thread;
	  pthread_create (&thread, NULL, loader, NULL);
	  for (time_t end = time (NULL) + 5; time (NULL) < end; )
	    {
	      pid_t child = fork ();
	      if (child == 0) _exit (0);
	      if (child < 0) { count->error = errno; ++count->failed; }
	      else waitpid (child, NULL, 0);
	      ++count->forks;
	    }
	  _exit (0);
	}
      int last = -1, idle = 0;
      while (waitpid (pid, NULL, WNOHANG) == 0)
	{
	  idle = count->forks == last ? idle + 1 : 0;
	  last = count->forks;
	  if (idle >= 100)
	    {
	      ++hangs;
	      kill (pid, SIGKILL);
	      sleep (3);
	      killed = waitpid (pid, NULL, WNOHANG) == pid;
	      break;
	    }
	  usleep (100000);
	}
    }
  printf ("%s: %d of %d fork()s failed (%s), expected 0\n", count->failed ? "BUG" : "ok", count->failed, count->forks, strerror (count->error));
  printf ("%s: %d fork()s hung for more than 10 s%s, expected 0\n", hangs ? "BUG" : "ok", hangs, !hangs ? "" : killed ? ", until SIGKILL" : ", also after SIGKILL");
}
