/* mq_notify() accepts SIGEV_THREAD, but never calls the function. */
#include "common.h"
static volatile int got;
static void function (union sigval v) { got = v.sival_int; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigevent ev = { .sigev_notify = SIGEV_THREAD, .sigev_notify_function = function, .sigev_value.sival_int = 42 };
  mqd_t m = make ("/sigevthread", 4, 64, 0);
  errno = 0;
  int n = mq_notify (m, &ev);
  mq_send (m, "x", 1, 0);
  sleep (1);
  printf ("%s: mq_notify() with SIGEV_THREAD: %d, %s, the function was %s, expected a call\n",
	  got == 42 ? "ok" : "BUG", n, strerror (errno), got == 42 ? "called" : "not called");
  mq_unlink ("/sigevthread");
}
