/* sysconf (_SC_NPROCESSORS_ONLN) counts processor group 0 once for each group,
   instead of adding up the groups. This needs a computer with more than 64
   CPUs, so GetLogicalProcessorInformationEx is replaced in this process by one
   that reports those of such a computer, as the kernel's function
   KeQueryLogicalProcessorRelationship writes them. cygwin1.dll is unchanged. */
#include <stdio.h>
#include <unistd.h>
#include <sys/sysinfo.h>
#include "iathook.h"

static int active_groups, max_groups, cpus[2];

static BOOL WINAPI
fake (LOGICAL_PROCESSOR_RELATIONSHIP rel,
      PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX p, PDWORD len)
{
  DWORD size = 32 + active_groups * sizeof (PROCESSOR_GROUP_INFO);
  if (rel != RelationGroup || *len < size)
    return FALSE;
  memset (p, 0, size);
  p->Relationship = rel;
  p->Size = *len = size;
  p->Group.MaximumGroupCount = max_groups;
  p->Group.ActiveGroupCount = active_groups;
  for (int i = 0; i < active_groups; i++)
    {
      p->Group.GroupInfo[i].MaximumProcessorCount = cpus[i];
      p->Group.GroupInfo[i].ActiveProcessorCount = cpus[i];
      p->Group.GroupInfo[i].ActiveProcessorMask = cpus[i] == 64 ? ~0ULL : (1ULL << cpus[i]) - 1;
    }
  return TRUE;
}

static void
check (const char *what, int max, int active, int a, int b)
{
  max_groups = max; active_groups = active; cpus[0] = a; cpus[1] = b;
  long onln = sysconf (_SC_NPROCESSORS_ONLN), conf = sysconf (_SC_NPROCESSORS_CONF);
  long want = a + b;
  printf ("%s: %s: _SC_NPROCESSORS_ONLN is %ld, _SC_NPROCESSORS_CONF is %ld, get_nprocs() is %d, expected %ld\n",
	  onln == want && conf == want ? "ok" : "BUG", what, onln, conf, get_nprocs (), want);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!hook ("KERNEL32.dll", "GetLogicalProcessorInformationEx", fake))
    return puts ("can't replace the function"), 2;
  check ("groups of 64 and 64 CPUs", 2, 2, 64, 64);
  check ("groups of 64 and 48 CPUs", 2, 2, 64, 48);
  check ("groups of 20 and 60 CPUs", 2, 2, 20, 60);
  check ("one group of 32 CPUs, a second one is possible", 2, 1, 32, 0);
  return 0;
}
