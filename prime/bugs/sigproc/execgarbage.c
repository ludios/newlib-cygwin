/* After exec(), reaping a child of before closes a random handle value.
   Windows only tells about the invalid handle if a debugger runs the process,
   so this program runs itself under strace. */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/wait.h>
#include <windows.h>

static volatile int n;
static LONG CALLBACK veh (EXCEPTION_POINTERS *p)
{
  if (p->ExceptionRecord->ExceptionCode != 0xC0000008)
    return EXCEPTION_CONTINUE_SEARCH;
  n++;
  return EXCEPTION_CONTINUE_EXECUTION;
}
static void child (int ms) { if (!fork ()) { usleep (ms * 1000); _exit (0); } }
static int waitall (void) { n = 0; while (waitpid (-1, NULL, 0) > 0) ; return n; }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    return system ("strace -o /dev/null ./execgarbage 1");
  if (argc == 2)
    {
      for (int i = 0; i < 5; i++) child (2000);
      execl ("/proc/self/exe", "execgarbage", "1", "2", NULL);
      return 1;
    }
  AddVectoredExceptionHandler (1, veh);
  CloseHandle ((HANDLE) 0xfff0);
  if (!n) { printf ("? a wrong CloseHandle() isn't noticed\n"); return 1; }
  int a = waitall ();
  for (int i = 0; i < 5; i++) child (100);
  int b = waitall ();
  printf ("%s: reaping 5 children from before exec() closed %d invalid handles, 5 new ones %d (expected 0)\n", a ? "BUG" : "ok", a, b);
  return 0;
}
