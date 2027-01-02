/* If sig_send() fails, commune_request() closes two handles a second time.
   Windows only tells about the invalid handle if a debugger runs the process,
   so this program runs itself under strace. */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <windows.h>
#include <sys/cygwin.h>

static volatile int n;
static LONG CALLBACK veh (EXCEPTION_POINTERS *p)
{
  if (p->ExceptionRecord->ExceptionCode != 0xC0000008)
    return EXCEPTION_CONTINUE_SEARCH;
  n++;
  return EXCEPTION_CONTINUE_EXECUTION;
}
static int get (pid_t pid)
{
  char name[50], buf[100];
  sprintf (name, "/proc/%d/cmdline", pid);
  n = 0;
  int fd = open (name, O_RDONLY), r = read (fd, buf, 100);
  close (fd);
  return n;
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    return system ("strace -o /dev/null ./communeclose 1");
  pid_t pid = fork ();
  if (!pid)
    {
      sigset_t s; sigemptyset (&s); sigaddset (&s, SIGRTMIN);
      sigprocmask (SIG_BLOCK, &s, NULL);
      for (;;) pause ();
    }
  sleep (1);
  AddVectoredExceptionHandler (1, veh);
  CloseHandle ((HANDLE) 0xfff0);
  if (!n) { printf ("? a wrong CloseHandle() isn't noticed\n"); return 1; }
  int a = get (pid);
  for (int i = 0; i < 1500 && !sigqueue (pid, SIGRTMIN, (union sigval) { .sival_int = i }); i++) ;
  int b = get (pid);
  printf ("%s: reading /proc/%d/cmdline of a process whose signal pipe is full closes %d invalid handles, before that %d (expected 0)\n", b ? "BUG" : "ok", pid, b, a);
  TerminateProcess (OpenProcess (PROCESS_TERMINATE, FALSE, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid)), 1);
  return 0;
}
