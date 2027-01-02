/* A thread is cancelled while it waits in syslog() for a slow syslogd */
#include "log.h"
static void *flood (void *arg)
{
  static char big[20000];
  memset (big, 'x', sizeof big - 1);
  for (;;)
    syslog (LOG_INFO, "%s", big);
}
static void *drain (void *arg)
{
  static char buf[65536];
  while (read ((long) arg, buf, sizeof buf) > 0)
    ;
  return NULL;
}
static void *watch (void *arg)
{
  sleep (10);
  printf ("BUG: syslog() in another thread hangs for 10 s after pthread_cancel(), expected no hang\n");
  _exit (1);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = start_syslogd (SOCK_STREAM);
  pthread_t t, d, w;
  pthread_create (&t, NULL, flood, NULL);
  long c = accept (s, NULL, NULL);
  sleep (2);			/* now it waits in syslog() */
  pthread_cancel (t);
  void *res;
  pthread_join (t, &res);
  printf ("the thread %s\n", res == PTHREAD_CANCELED ? "was cancelled" : "has ended");
  pthread_create (&d, NULL, drain, (void *) c);	/* syslogd works again */
  pthread_create (&w, NULL, watch, NULL);
  syslog (LOG_INFO, "hello");
  printf ("ok: syslog() in another thread returned\n");
  _exit (0);
}
