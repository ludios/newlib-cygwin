/* The Windows path of the root directory with a backslash becomes "//". */
#include <stdio.h>
#include <string.h>
#include <sys/cygwin.h>
int main (void)
{
  char win[1024], posix[1024];
  setvbuf (stdout, NULL, _IONBF, 0);
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/", win, sizeof win);
  if (win[strlen (win) - 1] != '\\')
    strcat (win, "\\");
  cygwin_conv_path (CCP_WIN_A_TO_POSIX, win, posix, sizeof posix);
  printf ("%s %s -> %s, expected /\n", strcmp (posix, "/") ? "BUG" : "ok", win, posix);
  return 0;
}
