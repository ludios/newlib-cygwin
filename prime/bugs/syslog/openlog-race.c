/* One thread calls openlog(), another one syslog() */
#include "log.h"
static int s;
static void *drain (void *arg)
{
  static char buf[65536];
  for (;;)
    recv (s, buf, sizeof buf, 0);
}
static void *open_it (void *arg)
{
  static char name[3000];
  memset (name, 'n', sizeof name - 1);
  for (;;)
    {
      openlog ("a", 0, LOG_USER);
      openlog (name, 0, LOG_USER);
    }
}
static void race (int arg)
{
  pthread_t t, d;
  pthread_create (&d, NULL, drain, NULL);
  pthread_create (&t, NULL, open_it, NULL);
  time_t end = time (NULL) + 8;
  long n = 0;
  while (time (NULL) < end)
    syslog (LOG_INFO, "hello"), n++;
  printf ("%ld messages\n", n);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  s = start_syslogd (SOCK_DGRAM);
  int st = in_child (race, 0);
  printf ("%s: with openlog() in one thread and syslog() in another, the program %s, expected status 0\n",
	  st ? "BUG" : "ok", status_text (st));
}
