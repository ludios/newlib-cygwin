/* sysinfo() reads memory that nobody has set if Windows has no page file. Then
   the kernel (MmGetPageFileInformation in ntoskrnl.exe 10.0.26300) succeeds with
   a length of 0, and only sets NextEntryOffset and CurrentSize to 0. Here,
   NtQuerySystemInformation is replaced in this process by one that does the
   same. cygwin1.dll is unchanged. */
#include <stdio.h>
#include <sys/sysinfo.h>
#include "iathook.h"

static LONG (NTAPI *orig) (int, void *, ULONG, ULONG *);

static LONG NTAPI
fake (int class, void *buf, ULONG size, ULONG *len)
{
  if (class != 18 /* SystemPagefileInformation */)
    return orig (class, buf, size, len);
  ((ULONG *) buf)[0] = 0; /* NextEntryOffset */
  ((ULONG *) buf)[1] = 0; /* CurrentSize */
  if (len)
    *len = 0;
  return 0;
}

int
main (void)
{
  struct sysinfo si;

  setvbuf (stdout, NULL, _IONBF, 0);
  orig = hook ("ntdll.dll", "NtQuerySystemInformation", fake);
  if (!orig)
    return puts ("can't replace the function"), 2;
  if (sysinfo (&si))
    return perror ("sysinfo"), 2;
  printf ("%s: without a page file, totalswap is %lu and freeswap is %lu pages (%lu GB), expected 0 and 0\n",
	  si.totalswap || si.freeswap ? "BUG" : "ok", si.totalswap, si.freeswap,
	  si.freeswap * si.mem_unit >> 30);
  FILE *f = fopen ("/proc/meminfo", "r");
  char line[200];
  while (f && fgets (line, sizeof line, f))
    if (!strncmp (line, "Swap", 4))
      printf ("/proc/meminfo: %s", line);
  return 0;
}
