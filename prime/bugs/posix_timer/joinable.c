/* SIGEV_THREAD with attributes that only set the stack size: what is left of
   each thread after it has ended?  */
#include <malloc.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <windows.h>

static volatile int hits;
static void notify (union sigval v) { __sync_fetch_and_add (&hits, 1); }

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_attr_t attr;
  pthread_attr_init (&attr);
  pthread_attr_setstacksize (&attr, 65536);
  timer_t t;
  struct sigevent ev = {.sigev_notify = SIGEV_THREAD};
  ev.sigev_notify_function = notify;
  ev.sigev_notify_attributes = &attr;
  timer_create (CLOCK_MONOTONIC, &ev, &t);
  struct itimerspec it = {{0, 10000000}, {0, 10000000}}, off = {0};
  timer_settime (t, 0, &it, NULL);
  sleep (1);
  int h0 = hits;
  DWORD a, b;
  size_t m0 = mallinfo ().uordblks;
  GetProcessHandleCount (GetCurrentProcess (), &a);
  sleep (5);
  timer_settime (t, 0, &off, NULL);
  usleep (200000);
  int h = hits - h0;
  GetProcessHandleCount (GetCurrentProcess (), &b);
  printf ("%s: %d expirations left %ld handles and %ld bytes of malloc()\n",
	  (long) (b - a) > h / 2 ? "BUG" : "ok", h, (long) b - a,
	  (long) (mallinfo ().uordblks - m0));
  return 0;
}
