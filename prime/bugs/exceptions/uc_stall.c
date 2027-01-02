/* setcontext() and swapcontext() that unblock a pending signal must deliver
   it, without waiting. */
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

static volatile int got;
static void h (int s) { got++; }
static double now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec / 1e9;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sigset_t s;
  static ucontext_t c;
  signal (SIGUSR1, h);
  sigemptyset (&s);
  sigaddset (&s, SIGUSR1);
  volatile double t = now ();
  for (volatile int i = 0; i < 20; i++)
    {
      volatile int once = 0;
      getcontext (&c);
      if (!once++)
	{
	  sigprocmask (SIG_BLOCK, &s, 0);
	  raise (SIGUSR1);
	  setcontext (&c);
	}
    }
  t = (now () - t) / 20 * 1000;
  printf ("%s: 20 calls of setcontext() took %.1f ms each and delivered %d of 20 signals\n", got == 20 && t < 50 ? "ok" : "BUG", t, got);
  return 0;
}
