/* Start this program again as a Windows program would: with pipes that
   CreatePipe() has made.  Then it opens /dev/stdin etc. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/cygwin.h>
#include <windows.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      const char *names[] = { "/dev/stdin", "/dev/stdout", "/dev/stderr", "/dev/fd/1" };
      for (int i = 0; i < 4; i++)
	{
	  errno = 0;
	  int fd = open (names[i], i ? O_WRONLY : O_RDONLY);
	  printf ("%s open (\"%s\") returned %d, %s; expected a descriptor\n", fd >= 0 ? "ok" : "BUG", names[i], fd, strerror (errno));
	}
      return 0;
    }
  char exe[MAX_PATH], path[MAX_PATH], b[4000]; DWORD n;
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/proc/self/exe", exe, sizeof exe);
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/bin", path, sizeof path);
  SetEnvironmentVariableA ("PATH", path);
  SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
  HANDLE ir, iw, or, ow;
  CreatePipe (&ir, &iw, &sa, 0); CreatePipe (&or, &ow, &sa, 0);
  SetHandleInformation (iw, HANDLE_FLAG_INHERIT, 0); SetHandleInformation (or, HANDLE_FLAG_INHERIT, 0);
  STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = ir; si.hStdOutput = ow; si.hStdError = ow;
  if (!CreateProcessA (exe, (char []) { "x child" }, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    { printf ("CreateProcess: %lu\n", GetLastError ()); return 1; }
  CloseHandle (ow); CloseHandle (ir); CloseHandle (iw);
  while (ReadFile (or, b, sizeof b, &n, NULL)) fwrite (b, 1, n, stdout);
}
