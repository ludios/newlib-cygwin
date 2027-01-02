/* errno after the first syslog() if no syslogd runs */
#include "log.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("/dev/log");
  errno = EACCES;
  syslog (LOG_INFO, "syslog-bugs: errno test");
  int err = errno;
  printf ("%s: errno is %d after syslog(), expected %d as before\n", err == EACCES ? "ok" : "BUG", err, EACCES);
}
