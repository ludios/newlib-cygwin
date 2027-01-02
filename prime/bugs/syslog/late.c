/* syslogd is started after the program's first syslog() */
#include "log.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("/dev/log");
  syslog (LOG_INFO, "syslog-bugs: too early");
  int s = start_syslogd (SOCK_DGRAM);
  syslog (LOG_INFO, "syslog-bugs: later");
  char *later = next_message (s);
  closelog ();
  openlog ("late", 0, LOG_USER);
  syslog (LOG_INFO, "syslog-bugs: after closelog");
  char *closed = next_message (s);
  printf ("%s: syslogd got \"%s\", and after closelog() \"%s\", expected both messages\n",
	  strstr (later, "later") && strstr (closed, "after") ? "ok" : "BUG", later, closed);
}
