/* A Windows program that Cygwin has started, such as the launchers that pip
   makes, starts a Cygwin program with the STARTUPINFO that it got itself. */
#include "native.h"

static DWORD
run (const char *program, int pass_on)
{
  char line[] = "true";
  STARTUPINFOA si;
  PROCESS_INFORMATION pi;
  DWORD code = -1;

  GetStartupInfoA (&si);
  if (!pass_on)
    {
      si.cbReserved2 = 0;
      si.lpReserved2 = NULL;
    }
  if (!CreateProcessA (program, line, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    print ("CreateProcess: error %lu\n", GetLastError ());
  WaitForSingleObject (pi.hProcess, 10000);
  GetExitCodeProcess (pi.hProcess, &code);
  return code;
}

static void
work (void)
{
  char path[MAX_PATH + 20];

  int n = GetModuleFileNameA (NULL, path, MAX_PATH);
  while (n && path[n - 1] != '\\')
    n--;
  lstrcpyA (path + n, "..\\bin\\true.exe");
  print ("without lpReserved2, true.exe exits with 0x%lx\n", run (path, 0));
  DWORD code = run (path, 1);
  print ("%s: with the STARTUPINFO from GetStartupInfo(), true.exe exits with 0x%lx, expected 0\n",
	 code ? "BUG" : "ok", code);
}
