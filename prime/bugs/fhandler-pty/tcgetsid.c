/* tcgetsid() of a master */
#include "pt.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = forkpty (&m, NULL, NULL, NULL);
  if (pid == 0) { sleep (3); _exit (0); }
  usleep (500000);
  pid_t sid = tcgetsid (m);
  result (sid != pid, "tcgetsid (master): %d, %s (expected: %d)", sid, sid < 0 ? strerror (errno) : "no error", pid);
}
