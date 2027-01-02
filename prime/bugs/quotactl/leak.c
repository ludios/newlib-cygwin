/* quotactl() never closes the handle that it opens.  ADMIN=1 */
#include "vhd.h"
#include <winioctl.h>

static DWORD
handles (void)
{
  DWORD n = 0;
  GetProcessHandleCount (GetCurrentProcess (), &n);
  return n;
}

/* What "umount", "chkdsk" and ejecting a disk need.  */
static int
can_lock (void)
{
  char path[100];
  DWORD n;
  strcpy (path, vhd_dir);
  path[strlen (path) - 1] = '\0';
  HANDLE h = CreateFileA (path, GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL);
  int ok = DeviceIoControl (h, FSCTL_LOCK_VOLUME, NULL, 0, NULL, 0, &n, NULL);
  if (!ok)
    printf ("FSCTL_LOCK_VOLUME: Windows error %lu\n", GetLastError ());
  CloseHandle (h);
  return ok;
}

int
main (void)
{
  unsigned fmt;
  vhd_create ();
  int lock1 = can_lock ();
  quota (Q_GETFMT, 0, &fmt);
  int lock2 = can_lock ();
  DWORD before = handles ();
  for (int i = 0; i < 1000; i++)
    quota (Q_GETFMT, 0, &fmt);
  DWORD after = handles ();
  printf ("%s: 1000 calls of quotactl (Q_GETFMT) left %ld handles open, expected 0; the disk could be locked before: %s, after the first call: %s\n",
	  after - before < 100 ? "ok" : "BUG", (long) (after - before), lock1 ? "yes" : "no", lock2 ? "yes" : "no");
  return 0;
}
