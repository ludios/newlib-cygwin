/* logout() returns 1 although it may not write to utmp.  On Linux, mount the
   directory of utmp read-only meanwhile.  */
#include "ut.h"
#include <sys/mount.h>

int
main (void)
{
  char got[100];
  int ret;

  fresh ();
  append ("pty7", "7", "alice");
  chmod (UTMP, 0444);
#ifndef __CYGWIN__
  mount ("x", "/run", "tmpfs", MS_REMOUNT | MS_RDONLY, NULL);
#endif
  ret = logout ("pty7");
  sprintf (got, "%d, utmp: %s", ret, records (UTMP));
  result (ret != 0, "logout() with a read-only utmp", got,
	  "0, utmp: pty7:alice:7");
  return 0;
}
