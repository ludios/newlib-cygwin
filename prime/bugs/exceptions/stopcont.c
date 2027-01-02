/* SIGSTOP and SIGCONT for a process, one thread of which creates threads, or
   sends signals. */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile struct { int work, round; const char *doing; } *shared;
static void *nop (void *a) { return a; }
static void *creator (void *a)
{
  for (;;)
    {
      pthread_t t;
      if (!pthread_create (&t, 0, nop, 0))
	pthread_join (t, 0);
      shared->work++;
    }
}
static void *killer (void *a)
{
  for (;;)
    {
      kill (getpid (), SIGUSR1);
      shared->work++;
    }
}

static int ended (pid_t pid)	/* within 5 s */
{
  int st;
  for (int i = 0; i < 250; i++, usleep (20000))
    if (waitpid (pid, &st, WNOHANG) == pid)
      return 1;
  return 0;
}

static void try (const char *name, void *(*func) (void *), int n)
{
  pid_t pid, stopper;
  shared->round = shared->work = 0;
  if (!(pid = fork ()))
    {
      pthread_t t;
      signal (SIGUSR1, SIG_IGN);
      for (int i = 0; i < n; i++)
	pthread_create (&t, 0, func, 0);
      for (;;)
	pause ();
    }
  usleep (300000);
  if (!(stopper = fork ()))
    for (;;)
      {
	shared->doing = "kill (pid, SIGSTOP) doesn't return";
	kill (pid, SIGSTOP);
	usleep (20000 + shared->round % 20 * 1000);
	shared->doing = "kill (pid, SIGCONT) doesn't return";
	kill (pid, SIGCONT);
	shared->doing = "the threads don't go on after SIGCONT";
	for (int old = shared->work; shared->work == old;)
	  usleep (1000);
	shared->round++;
      }
  for (int old = -1; shared->round < 150 && shared->round != old;)
    {
      old = shared->round;
      for (int i = 0; i < 80 && shared->round == old; i++)
	usleep (100000);
    }
  if (shared->round >= 150)
    printf ("ok: %s: %d times stopped and continued\n", name, shared->round);
  else
    printf ("BUG: %s: since 8 s, %s, in round %d\n", name, shared->doing, shared->round);
  /* SIGKILL also hangs then, so let another process try it */
  pid_t other = fork ();
  if (!other)
    {
      kill (stopper, SIGKILL);
      kill (pid, SIGCONT);
      kill (pid, SIGKILL);
      _exit (0);
    }
  ended (other);
  if (!ended (pid))
    printf ("BUG: %s: SIGKILL has no effect on the process\n", name);
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  shared = mmap (0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  try ("2 threads that create threads", creator, 2);
  try ("a thread that sends signals", killer, 1);
  return 0;
}
