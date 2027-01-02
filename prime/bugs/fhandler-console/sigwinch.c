/* A program that calls poll() with a timeout misses most SIGWINCH */
#define SECONDS 30
#include "con.h"
static volatile int got, stop;
static void handler (int s) { got++; }
static void *
resize (void *u)
{
  HANDLE h = screen ();
  for (int i = 0; i < 20; i++)
    {
      SMALL_RECT r = { 0, 0, i % 2 ? 99 : 79, 24 };
      SetConsoleWindowInfo (h, TRUE, &r);
      usleep (200000);
    }
  stop = 1;
  return NULL;
}
static void
run (const char *name, int ms)
{
  pthread_t t;
  sigset_t s;
  struct pollfd p = { 0, POLLIN };
  got = stop = 0;
  sigemptyset (&s);
  sigaddset (&s, SIGWINCH);
  pthread_sigmask (SIG_BLOCK, &s, NULL);
  pthread_create (&t, NULL, resize, NULL);
  pthread_sigmask (SIG_UNBLOCK, &s, NULL);
  while (!stop)
    if (ms)
      poll (&p, 1, ms);
    else
      usleep (10000);
  pthread_join (t, NULL);
  report ("%s: %s: %d SIGWINCH for 20 changes of the size (expected: 20)\n",
	  got < 20 ? "BUG" : "ok", name, got);
}
static void
test (void)
{
  struct sigaction a = { .sa_handler = handler };
  sigaction (SIGWINCH, &a, NULL);
  signal (SIGINT, SIG_IGN);
  set_raw (1, 0);
  run ("usleep (10000) in a loop", 0);
  run ("poll (..., 16) in a loop", 16);
}
