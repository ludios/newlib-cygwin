/* On Linux, every user may ask for the own quota, and use Q_GETFMT, Q_GETINFO
   and Q_SYNC.  Here, quotactl() always fails for a user who isn't elevated,
   although Windows tells the quota.  Run it without ADMIN=1.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <pwd.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/quota.h>
#include <windows.h>
#include <winternl.h>
#include <sddl.h>

NTSTATUS NTAPI NtQueryQuotaInformationFile (HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, BOOLEAN, PVOID, ULONG, PSID, BOOLEAN);

int
main (void)
{
  char line[200], dev[20], sidstr[200];
  FILE *f = fopen ("/proc/partitions", "r");
  int failed = 0;
  struct dqblk q;
  struct dqinfo info;
  unsigned fmt;

  setvbuf (stdout, NULL, _IONBF, 0);
  strcpy (dev, "/dev/");
  while (fgets (line, sizeof line, f))
    if (strstr (line, "C:\\"))
      sscanf (line, "%*d %*d %*d %14s", dev + 5);

  /* Windows tells the quota through the root directory.  */
  struct { ULONG next, len; BYTE sid[68]; } get = { 0 };
  struct { ULONG next, len; LARGE_INTEGER time, used, threshold, limit; BYTE sid[68]; } out = { 0 };
  IO_STATUS_BLOCK io;
  PSID sid;
  strcpy (sidstr, strstr (getpwuid (getuid ())->pw_gecos, "S-1-"));
  ConvertStringSidToSidA (sidstr, &sid);
  get.len = GetLengthSid (sid);
  CopySid (sizeof get.sid, get.sid, sid);
  HANDLE h = CreateFileA ("C:\\", FILE_READ_DATA, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
  NTSTATUS status = NtQueryQuotaInformationFile (h, &io, &out, 124, TRUE, &get, 88, NULL, TRUE);
  printf ("NtQueryQuotaInformationFile (root directory) for the own user: status 0x%lx\n", (long) status);

  struct { const char *name; int cmd; void *addr; } calls[] = {
    { "Q_GETQUOTA for the own uid", Q_GETQUOTA, &q },
    { "Q_GETFMT", Q_GETFMT, &fmt },
    { "Q_GETINFO", Q_GETINFO, &info },
    { "Q_SYNC", Q_SYNC, NULL },
  };
  for (int i = 0; i < 4; i++)
    {
      int r = quotactl (QCMD (calls[i].cmd, USRQUOTA), dev, getuid (), (caddr_t) calls[i].addr);
      printf ("%s: %s\n", calls[i].name, r ? strerror (errno) : "works");
      failed += r != 0;
    }
  printf ("%s: %d of 4 calls of quotactl() for %s that need no privilege on Linux failed, expected 0\n", failed ? "BUG" : "ok", failed, dev);
  return 0;
}
