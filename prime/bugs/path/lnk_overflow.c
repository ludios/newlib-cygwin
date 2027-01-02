/* A crafted .lnk file overflows symlink_info::contents on the stack of every program that looks at it.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <dirent.h>
#include <windows.h>
int main (int argc, char **argv)
{
  static char f[76 + 2 + 40000];
  unsigned char magic[] = {0x01,0x14,0x02,0,0,0,0,0,0xc0,0,0,0,0,0,0,0x46};
  mkdir ("evildir", 0755); chdir ("evildir");
  int len = argc > 1 ? atoi (argv[1]) : 4200, fd, st;
  setvbuf (stdout, NULL, _IONBF, 0);
  *(int *) f = 76; memcpy (f + 4, magic, 16); *(int *) (f + 20) = 4 | 8; *(int *) (f + 60) = 1;
  *(short *) (f + 76) = len; memset (f + 78, 'A', len); memcpy (f + 78, ":\\", 2);
  SetFileAttributesA ("evil.lnk", FILE_ATTRIBUTE_NORMAL); DeleteFileA ("evil.lnk");
  fd = open ("evil.lnk", O_CREAT | O_TRUNC | O_WRONLY | O_BINARY, 0644); write (fd, f, 78 + len + 2); close (fd);
  SetFileAttributesA ("evil.lnk", FILE_ATTRIBUTE_READONLY);
  if (!fork ()) { struct stat s; errno = 0; int r = lstat ("evil", &s); printf ("lstat: %d, %s\n", r, strerror (errno)); _exit (0); }
  wait (&st);
  DIR *d = opendir ("."); struct dirent *e; int n = 0; errno = 0; while ((e = readdir (d))) n++;
  printf ("   readdir() in this directory: %d entries, then %s\n", n, strerror (errno)); closedir (d);
  SetFileAttributesA ("evil.lnk", FILE_ATTRIBUTE_NORMAL); DeleteFileA ("evil.lnk");
  if (WIFSIGNALED (st)) printf ("BUG: lstat() of a crafted .lnk file kills the process with signal %d, expected: an ordinary file\n", WTERMSIG (st));
  else if (WEXITSTATUS (st)) printf ("BUG: lstat() of a crafted .lnk file ended the process with status 0x%x, expected 0\n", WEXITSTATUS (st));
  else puts ("ok");
  return 0;
}
