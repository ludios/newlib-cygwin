/* /proc/cpuinfo in a Windows job whose processes may only use some CPUs.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sched.h>
#include <windows.h>

static void
mask (const char *when)
{
  DWORD_PTR pm = 0, sm = 0;
  GROUP_AFFINITY ga = {0};
  GetProcessAffinityMask (GetCurrentProcess (), &pm, &sm);
  GetThreadGroupAffinity (GetCurrentThread (), &ga);
  printf ("%s: GetProcessAffinityMask %lx, GetThreadGroupAffinity %d:%lx, cpu %d\n", when, (long) pm, ga.Group, (long) ga.Mask, sched_getcpu ());
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mask ("at first");
  HANDLE job = CreateJobObjectW (NULL, NULL);
  JOBOBJECT_BASIC_LIMIT_INFORMATION li = {0};
  li.LimitFlags = JOB_OBJECT_LIMIT_AFFINITY;
  li.Affinity = 6;
  printf ("%d ", SetInformationJobObject (job, JobObjectBasicLimitInformation, &li, sizeof li));
  printf ("%d, error %lu\n", AssignProcessToJobObject (job, GetCurrentProcess ()), GetLastError ());
  mask ("in the job");
  char buf[65536];
  int p[2], save = dup (2), noise = 0, r;
  pipe (p);
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  dup2 (p[1], 2);
  int fd = open ("/proc/cpuinfo", O_RDONLY);
  dup2 (save, 2);
  r = read (p[0], buf, sizeof buf - 1);
  for (int i = 0; i < r; i++)
    noise += buf[i] == '\n';
  buf[r > 0 ? r : 0] = 0;
  printf ("stderr:\n%s", buf);
  mask ("after cpuinfo");
  r = read (fd, buf, sizeof buf - 1);
  buf[r] = 0;
  for (char *q = buf; (q = strstr (q, "\ninitial apicid")); q++)
    printf ("%.18s ", q + 1);
  printf ("\n%s: reading /proc/cpuinfo wrote %d lines to stderr, expected 0\n", noise ? "BUG" : "ok", noise);
}
