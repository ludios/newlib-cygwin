/* sched_setaffinity() for a process that may not be changed: EBADF, not EPERM.
   The child removes the right from everybody with a DACL, as a process of another
   user or an elevated one has it. */
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

int
main (void)
{
  cpu_set_t set;
  int p[2]; char c;
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  pid_t pid = fork ();
  if (!pid)
    {
      PSECURITY_DESCRIPTOR sd;
      /* Everyone: PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE */
      if (!ConvertStringSecurityDescriptorToSecurityDescriptorA ("D:P(A;;0x101000;;;WD)", 1, &sd, NULL)
	  || !SetKernelObjectSecurity (GetCurrentProcess (), DACL_SECURITY_INFORMATION, sd))
	printf ("DACL: error %u\n", (unsigned) GetLastError ());
      write (p[1], "", 1);
      pause ();
      _exit (0);
    }
  read (p[0], &c, 1);
  int r = sched_getaffinity (pid, sizeof set, &set);
  printf ("sched_getaffinity: %d, %d CPUs\n", r, CPU_COUNT (&set));
  CPU_ZERO (&set);
  CPU_SET (0, &set);
  errno = 0;
  r = sched_setaffinity (pid, sizeof set, &set);
  printf ("%s: sched_setaffinity: %d, %s, expected -1, %s\n",
	  errno == EPERM ? "ok" : "BUG", r, strerror (errno), strerror (EPERM));
  kill (pid, SIGKILL);
}
