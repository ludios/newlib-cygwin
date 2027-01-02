/* syslog() when the descriptor table is full, such as after accept() failed with EMFILE */
#include "log.h"
#include <sys/resource.h>
static void fill_and_log (int s)
{
  struct rlimit r = { 200, 200 };
  setrlimit (RLIMIT_NOFILE, &r);
  syslog (LOG_INFO, "first");
  while (open ("/dev/null", O_RDONLY) >= 0)
    ;
  syslog (LOG_ERR, "can't open: %m");
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = start_syslogd (SOCK_DGRAM);
  int st = in_child (fill_and_log, s);
  next_message (s);
  char *msg = next_message (s);
  printf ("%s: without free descriptors, syslog() %s, syslogd got \"%s\", expected status 0 and the message\n",
	  st || !strstr (msg, "Too many") ? "BUG" : "ok", status_text (st), msg);
}
