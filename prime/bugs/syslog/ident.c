/* openlog() with a name that isn't ASCII, in a program without setlocale() */
#include "log.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = start_syslogd (SOCK_DGRAM);
  const char *idents[] = { "d\xc3\xa4mon", "\xd1\x81\xd0\xbb\xd1\x83\xd0\xb3\xd0\xb0" };	/* dämon, слуга */
  for (int i = 0; i < 2; i++)
    {
      openlog (idents[i], 0, LOG_USER);
      syslog (LOG_INFO, "hello");
      char *msg = next_message (s);
      printf ("%s: syslogd got \"%s\", expected \"%s: hello\"\n", strstr (msg, idents[i]) ? "ok" : "BUG", msg, idents[i]);
    }
}
