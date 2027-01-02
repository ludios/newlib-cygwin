/* cygwin_conv_path() writes into the Windows path that it should only read. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <wchar.h>
#include <sys/cygwin.h>
int main (void)
{
  static const wchar_t unc[] = L"\\\\?\\UNC\\localhost\\share\\file";
  wchar_t vol[] = L"\\\\?\\Volume{12345678-0000-0000-0000-100000000000}\\file", copy[100];
  char posix[1024] = "";
  setvbuf (stdout, NULL, _IONBF, 0);
  errno = 0;
  int r = cygwin_conv_path (CCP_WIN_W_TO_POSIX, unc, posix, sizeof posix);
  printf ("%s constant UNC path: returned %d, errno %d (%s), \"%s\", expected 0, \"//localhost/share/file\"\n",
          r ? "BUG" : "ok", r, errno, strerror (errno), posix);
  wcscpy (copy, vol);
  errno = 0;
  r = cygwin_conv_path (CCP_WIN_W_TO_POSIX, vol, posix, sizeof posix);
  printf ("%s volume path: returned %d, \"%s\", argument is now \"%ls\", expected \"%ls\"\n",
          wcscmp (vol, copy) ? "BUG" : "ok", r, posix, vol, copy);
  return 0;
}
