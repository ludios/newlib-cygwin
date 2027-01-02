/* syslog() with a message larger than the stack */
#include "log.h"
static void log_it (int size)
{
  char *p = malloc (size + 1);
  memset (p, 'x', size);
  p[size] = 0;
  syslog (LOG_INFO, "%s", p);
}
static void *thread (void *arg)
{
  log_it (100000);
  return NULL;
}
static void log_in_thread (int arg)
{
  pthread_t t;
  pthread_attr_t a;
  pthread_attr_init (&a);
  pthread_attr_setstacksize (&a, 65536);
  pthread_create (&t, &a, thread, NULL);
  pthread_join (t, NULL);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = start_syslogd (SOCK_DGRAM);
  int st = in_child (log_it, 3000000);
  printf ("%s: a program that logged 3000000 bytes %s, expected status 0\n", st ? "BUG" : "ok", status_text (st));
  st = in_child (log_in_thread, 0);
  printf ("%s: a program that logged 100000 bytes in a thread with a stack of 64 KB %s, expected status 0\n", st ? "BUG" : "ok", status_text (st));
}
