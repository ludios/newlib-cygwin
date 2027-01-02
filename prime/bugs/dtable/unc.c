/* A file on a network share that a Windows program passes as standard output gets a wrong name,
   so Cygwin thinks that it doesn't exist.
   Usage: unc [WIN32-DIRECTORY]   (default: the current directory through \\localhost) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/cygwin.h>

static void child (const char *expected)
{
  int f = open ("unc.rep", O_WRONLY | O_CREAT | O_TRUNC, 0666);
  char link[1000]; struct stat st;
  int n = readlink ("/proc/self/fd/1", link, sizeof link - 1);
  link[n < 0 ? 0 : n] = 0;
  write (1, "hello\n", 6);
  errno = 0; int r = ftruncate (1, 3), e = errno;
  dprintf (f, "%s: ftruncate (1, 3) = %d (%s), expected 0\n", r ? "BUG" : "ok", r, strerror (e));
  errno = 0; r = access ("/dev/stdout", W_OK), e = errno;
  dprintf (f, "%s: access (\"/dev/stdout\") = %d (%s), expected 0\n", r ? "BUG" : "ok", r, strerror (e));
  dprintf (f, "%s: /proc/self/fd/1 is '%s', expected '%s'\n", strcasecmp (link, expected) ? "BUG" : "ok", link, expected);
  fchmod (1, 0640); fstat (1, &st);
  dprintf (f, "%s: after fchmod (1, 0640), fstat () returns the mode %o, expected 100640\n", S_ISREG (st.st_mode) ? "ok" : "BUG", st.st_mode);
}
int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c == 3 && !strcmp (v[1], "child")) { child (v[2]); return 0; }
  char w[1000], exe[1000], cmd[3000], posix[1000], u[1000];
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, ".", w, sizeof w);
  if (c > 1) snprintf (u, sizeof u, "%s\\unc.txt", v[1]);
  else snprintf (u, sizeof u, "\\\\localhost\\%c$%s\\unc.txt", w[0], w + 2);
  cygwin_conv_path (CCP_WIN_A_TO_POSIX, u, posix, sizeof posix);
  SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
  HANDLE h = CreateFileA (u, GENERIC_READ | GENERIC_WRITE, 7, &sa, CREATE_ALWAYS, 0, NULL);
  if (h == INVALID_HANDLE_VALUE) { printf ("%s: error %d\n", u, (int) GetLastError ()); return 1; }
  GetModuleFileNameA (NULL, exe, sizeof exe);
  snprintf (cmd, sizeof cmd, "unc child \"%s\"", posix);
  STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
  si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = h;
  if (!CreateProcessA (exe, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) { printf ("CreateProcess %d\n", (int) GetLastError ()); return 1; }
  WaitForSingleObject (pi.hProcess, 15000);
  CloseHandle (h);
  char b[4000]; int f = open ("unc.rep", O_RDONLY); int n = read (f, b, sizeof b); if (n > 0) write (1, b, n); close (f);
  unlink ("unc.txt"); unlink ("unc.rep");
  return 0;
}
