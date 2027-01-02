/* syslog() after syslogd, which uses a datagram socket, was restarted */
#include "log.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = start_syslogd (SOCK_DGRAM);
  syslog (LOG_INFO, "before");
  printf ("before: %s\n", next_message (s));
  close (s);
  s = start_syslogd (SOCK_DGRAM);
  int got = 0;
  for (int i = 0; i < 3; i++)
    {
      syslog (LOG_INFO, "after");
      got += strstr (next_message (s), "after") != NULL;
    }
  printf ("%s: the restarted syslogd got %d of 3 messages, expected 3\n", got == 3 ? "ok" : "BUG", got);
}
