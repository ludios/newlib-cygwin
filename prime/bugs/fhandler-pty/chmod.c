/* chmod() and chown() of a terminal that nobody has opened yet */
#include "pt.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  m = posix_openpt (O_RDWR | O_NOCTTY); grantpt (m); unlockpt (m);
  char *name = ptsname (m);
  int a = chmod (name, 0600) ? errno : 0, b = chown (name, getuid (), getgid ()) ? errno : 0;
  result (a || b, "chmod(): %s, chown(): %s (expected: no error)", a ? strerror (a) : "no error", b ? strerror (b) : "no error");
}
