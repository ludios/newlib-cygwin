// cygwin_internal (CW_GETPINFO*, ...) must not use more and more memory.
#include <windows.h>
#include <malloc.h>
#include <signal.h>
#include <stdio.h>
#include <sys/cygwin.h>
#include <sys/wait.h>
#include <unistd.h>

static long used (void) { struct mallinfo m = mallinfo (); return (long) (m.uordblks + m.hblkhd) / 1024; }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pids[5];
  for (int i = 0; i < 5; i++)
    if (!(pids[i] = fork ()))
      for (;;) pause ();

  cygwin_internal (CW_GETPINFO, pids[0]);
  long a = used ();
  for (int i = 0; i < 200; i++)
    cygwin_internal (CW_GETPINFO, pids[0]);
  long b = used ();
  printf ("%s 200 * CW_GETPINFO of one process: %ld KiB more memory in use, expected about 0\n", b - a > 1000 ? "BUG" : "ok", b - a);

  // List all processes, like ps
  for (int round = 0; round < 2; round++)
    {
      a = used ();
      for (int i = 0; i < 200; i++)
	for (int pid = 0; ; )
	  {
	    struct external_pinfo *p = (struct external_pinfo *) cygwin_internal (CW_GETPINFO_FULL, pid | CW_NEXTPID);
	    if (!p) break;
	    pid = p->pid;
	  }
      b = used ();
    }
  printf ("%s 200 lists with CW_GETPINFO_FULL: %ld KiB more memory in use, expected about 0\n", b - a > 1000 ? "BUG" : "ok", b - a);
  for (int i = 0; i < 5; i++)
    kill (pids[i], SIGKILL);
  return 0;
}
