/* unlink() of an open file with the DOS attribute "temporary", on a network share (run with ADMIN=1) and on FAT32. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <windows.h>
#include <sys/cygwin.h>
static void test (const char *dir, const char *bin)
{
  char w[300], name[300], left[300]; struct stat st;
  mkdir (dir, 0755);
  sprintf (name, "%s/temp-attribute", dir);
  sprintf (left, "%s/temp-attribute", bin);
  int fd = open (name, O_CREAT | O_RDWR, 0644);
  if (fd < 0) { perror (name); return; }
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, name, w, 300);
  SetFileAttributesA (w, FILE_ATTRIBUTE_TEMPORARY);	/* like chattr +t */
  int r = unlink (name);
  close (fd);
  int there = !stat (left, &st);
  printf ("%s: unlink (\"%s\") returned %d, and after close(), %s %s\n", there ? "BUG" : "ok", name, r, left, there ? "STILL EXISTS" : "doesn't exist");
  SetFileAttributesA (w, FILE_ATTRIBUTE_NORMAL); unlink (left); rmdir (dir);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("//localhost/c$/b/syscalls/test/ta", "//localhost/c$/b/syscalls/test/ta");
  test ("/cygdrive/f/syscalls", "/cygdrive/f/$RECYCLE.BIN");
  return 0;
}
