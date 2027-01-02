/* More than 64 CPUs: getgroup() and setgroup() in sched.cc use wrong words of
   the set.  Nothing but the answers of Windows is emulated: the program redirects
   some imports of the unchanged cygwin1.dll, so that it sees a machine with two
   processor groups of 64 CPUs.  */
#include <windows.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>

static GROUP_AFFINITY thread_ga = { ~0ULL, 1, { 0 } };	/* primary group: 1 */
static USHORT process_groups = 2;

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
      p->Group.GroupInfo[i].MaximumProcessorCount = 64;
      p->Group.GroupInfo[i].ActiveProcessorCount = 64;
      p->Group.GroupInfo[i].ActiveProcessorMask = ~0ULL;
    }
  return TRUE;
}
static BOOL WINAPI
my_procgroups (HANDLE h, PUSHORT count, PUSHORT groups)
{
  groups[0] = process_groups == 1 ? 1 : 0;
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

static int bad;
static void
check (const char *what, long got, long expected)
{
  printf ("%-4s%s: %ld, expected %ld\n", got == expected ? "ok" : "BUG", what, got, expected);
  bad |= got != expected;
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

  check ("sched_getaffinity, CPUs of 128", sched_getaffinity (0, sizeof set, &set) ?: CPU_COUNT (&set), 128);

  pthread_getaffinity_np (pthread_self (), sizeof set, &set);
  check ("pthread_getaffinity_np in group 1, has CPU 0", CPU_ISSET (0, &set), 0);
  check ("pthread_getaffinity_np in group 1, has CPU 64", CPU_ISSET (64, &set), 1);

  for (int cpu = 3; cpu < 128; cpu += 64)
    {
      memset (&thread_ga, 0, sizeof thread_ga);
      CPU_ZERO (&set);
      CPU_SET (cpu, &set);
      printf ("pthread_setaffinity_np ({%d})\n", cpu);
      check ("  result", pthread_setaffinity_np (pthread_self (), sizeof set, &set), 0);
      check ("  group given to Windows", thread_ga.Group, cpu / 64);
      check ("  mask given to Windows", thread_ga.Mask, 8);
    }
  /* A process that is only in group 1, as up to Windows 10, or by affinity */
  process_groups = 1;
  sched_getaffinity (0, sizeof set, &set);
  check ("sched_getaffinity of a process in group 1, has CPU 64", CPU_ISSET (64, &set), 1);
  puts (bad ? "BUG: affinity is wrong with more than 64 CPUs" : "ok");
  return bad;
}
