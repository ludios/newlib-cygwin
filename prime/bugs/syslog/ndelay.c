/* openlog() with LOG_NDELAY before chroot() */
#include "log.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = start_syslogd (SOCK_DGRAM);
  openlog ("ndelay", LOG_NDELAY, LOG_USER);
  mkdir ("jail", 0755);
  if (chroot ("jail"))
    perror ("chroot");
  syslog (LOG_INFO, "syslog-bugs: from the jail");
  char *msg = next_message (s);
  printf ("%s: syslogd got \"%s\", expected the message\n", strstr (msg, "jail") ? "ok" : "BUG", msg);
}
