/* sched_setaffinity() always fails on Windows 11 with more than one processor
   group, because there GetProcessGroupAffinity() returns all groups for a process
   without an affinity of its own.  Nothing but the answers of Windows is emulated: the program redirects
   some imports of the unchanged cygwin1.dll, so that it sees a machine with two
   processor groups of 40 CPUs, such as 2 * 20 cores.  */
#include <windows.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

static GROUP_AFFINITY thread_ga = { (1ULL << 40) - 1, 0, { 0 } };	/* primary group: 0 */
static USHORT process_groups = 2;
static DWORD_PTR process_mask;

static BOOL WINAPI
my_info (LOGICAL_PROCESSOR_RELATIONSHIP rel,
	 PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX p, PDWORD len)
{
  DWORD size = offsetof (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX, Group.GroupInfo[2]);
  if (rel != RelationGroup || *len < size)
    return SetLastError (ERROR_INVALID_PARAMETER), FALSE;
  memset (p, 0, size);
  p->Relationship = RelationGroup;
  p->Size = *len = size;
  p->Group.MaximumGroupCount = p->Group.ActiveGroupCount = 2;
  for (int i = 0; i < 2; i++)
    {
      p->Group.GroupInfo[i].MaximumProcessorCount = 40;
      p->Group.GroupInfo[i].ActiveProcessorCount = 40;
      p->Group.GroupInfo[i].ActiveProcessorMask = (1ULL << 40) - 1;
    }
  return TRUE;
}
static BOOL WINAPI
my_procgroups (HANDLE h, PUSHORT count, PUSHORT groups)
{
  groups[0] = 0;
  groups[1] = 1;
  *count = process_groups;
  return TRUE;
}
static BOOL WINAPI
my_getthread (HANDLE h, PGROUP_AFFINITY ga) { *ga = thread_ga; return TRUE; }
static BOOL WINAPI
my_setthread (HANDLE h, const GROUP_AFFINITY *ga, PGROUP_AFFINITY old)
{
  if (old) *old = thread_ga;
  thread_ga = *ga;
  return TRUE;
}

static BOOL WINAPI
my_setprocess (HANDLE h, DWORD_PTR mask) { process_mask = mask; return TRUE; }

static void
redirect (const char *name, void *to)
{
  char *base = (char *) GetModuleHandleA ("cygwin1.dll");
  IMAGE_NT_HEADERS *nt = (void *) (base + ((IMAGE_DOS_HEADER *) base)->e_lfanew);
  IMAGE_IMPORT_DESCRIPTOR *d = (void *) (base + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
  for (; d->Name; d++)
    {
      IMAGE_THUNK_DATA *n = (void *) (base + d->OriginalFirstThunk);
      IMAGE_THUNK_DATA *a = (void *) (base + d->FirstThunk);
      for (; n->u1.AddressOfData; n++, a++)
	if (!IMAGE_SNAP_BY_ORDINAL (n->u1.Ordinal)
	    && !strcmp ((char *) ((IMAGE_IMPORT_BY_NAME *) (base + n->u1.AddressOfData))->Name, name))
	  {
	    DWORD old;
	    VirtualProtect (a, sizeof *a, PAGE_READWRITE, &old);
	    a->u1.Function = (ULONG_PTR) to;
	    return;
	  }
    }
  printf ("%s not found\n", name);
}

int
main (void)
{
  cpu_set_t set;
  setvbuf (stdout, NULL, _IONBF, 0);
  redirect ("GetLogicalProcessorInformationEx", my_info);
  redirect ("GetProcessGroupAffinity", my_procgroups);
  redirect ("GetThreadGroupAffinity", my_getthread);
  redirect ("SetThreadGroupAffinity", my_setthread);
  redirect ("SetProcessAffinityMask", my_setprocess);
  CPU_ZERO (&set);
  CPU_SET (3, &set);
  for (process_groups = 1; process_groups <= 2; process_groups++)
    {
      process_mask = 0;
      int r = sched_setaffinity (0, sizeof set, &set);
      printf ("%s: %s, sched_setaffinity (0, {3}): %d, %s, expected 0\n", r ? "BUG" : "ok",
	      process_groups == 1 ? "only in group 0, as on Windows 10" : "in both groups, as on Windows 11",
	      r, r ? strerror (errno) : "");
    }
}
