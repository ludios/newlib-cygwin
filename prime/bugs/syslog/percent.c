/* "%%m" in the format of syslog() */
#include "log.h"
static void log_it (int s)
{
  errno = EBUSY;
  syslog (LOG_INFO, "load %d%%max on %s", 90, "host");
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = start_syslogd (SOCK_DGRAM);
  errno = ENOENT;
  syslog (LOG_INFO, "90%%max");
  char *msg = next_message (s);
  printf ("%s: \"90%%%%max\" gives \"%s\", expected \"90%%max\"\n", strstr (msg, "90%max") ? "ok" : "BUG", msg);
  int st = in_child (log_it, s);
  msg = next_message (s);
  printf ("%s: \"load %%d%%%%max on %%s\" %s and gives \"%s\", expected \"load 90%%max on host\"\n",
	  strstr (msg, "90%max on host") ? "ok" : "BUG", status_text (st), msg);
}
