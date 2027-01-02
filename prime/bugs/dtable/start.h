/* start.h: start this program again like a Windows program would */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };

static int start (const char *args, HANDLE in, HANDLE out, HANDLE err)
{
  char cmd[1000], exe[MAX_PATH];
  GetModuleFileNameA (NULL, exe, sizeof exe);
  snprintf (cmd, sizeof cmd, "\"%s\" %s", exe, args);
  STARTUPINFOA si = { sizeof si };
  PROCESS_INFORMATION pi;
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = in; si.hStdOutput = out; si.hStdError = err;
  if (!CreateProcessA (exe, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    { printf ("CreateProcess: %u\n", (unsigned) GetLastError ()); exit (1); }
  DWORD status;
  if (WaitForSingleObject (pi.hProcess, 15000) != WAIT_OBJECT_0)
    { TerminateProcess (pi.hProcess, 99); WaitForSingleObject (pi.hProcess, 5000); }
  GetExitCodeProcess (pi.hProcess, &status);
  CloseHandle (pi.hProcess);
  CloseHandle (pi.hThread);
  return status;	/* of a Cygwin program: the exit code */
}
