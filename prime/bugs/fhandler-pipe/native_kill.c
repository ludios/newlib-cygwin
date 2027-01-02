#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/cygwin.h>
#include <unistd.h>
#include <windows.h>
/* A Windows program starts a Cygwin program whose output is a pipe of Windows
   (CreatePipe), and doesn't read from it.  Can signals end that program? */
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char exe[MAX_PATH]; DWORD n; int err = 0;
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/bin/yes.exe", exe, sizeof exe);
  SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
  HANDLE or, ow;
  CreatePipe (&or, &ow, &sa, 0);
  SetHandleInformation (or, HANDLE_FLAG_INHERIT, 0);
  STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
  si.dwFlags = STARTF_USESTDHANDLES; 
  si.hStdInput = GetStdHandle (STD_INPUT_HANDLE); si.hStdOutput = ow; si.hStdError = GetStdHandle (STD_ERROR_HANDLE);
  if (!CreateProcessA (exe, "yes", NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) { printf ("CreateProcess %lu\n", GetLastError ()); return 1; }
  CloseHandle (ow);
  sleep (2);
  pid_t pid = cygwin_winpid_to_pid (pi.dwProcessId);
  printf ("pid %d\n", pid);
  int sigs[] = { SIGINT, SIGTERM, SIGKILL };
  for (int i = 0; i < 3; i++)
    {
      errno = 0;
      int r = kill (pid, sigs[i]);
      DWORD w = WaitForSingleObject (pi.hProcess, 3000);
      printf ("%s %s: kill() = %d, process %s\n", w == WAIT_OBJECT_0 ? "ok" : "BUG", strsignal (sigs[i]), r, w == WAIT_OBJECT_0 ? "has ended" : "still runs after 3 s");
      if (w == WAIT_OBJECT_0) break;
    }
  TerminateProcess (pi.hProcess, 1);
}
