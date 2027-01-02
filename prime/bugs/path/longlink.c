/* A native Windows symlink with a target of 1400 CJK characters, i.e. 4200 bytes */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <windows.h>
int main (int argc, char **argv)
{
  static wchar_t w[3000]; struct stat s; int r, i, n = 0; DIR *d; struct dirent *e;
  setvbuf (stdout, NULL, _IONBF, 0);
  for (i = 0; i < 1400; i++) w[i] = i % 100 == 99 ? '\\' : 0x4e00 + i % 50;
  mkdir ("ll", 0755); chdir ("ll"); for (i = 0; i < 5; i++) { char c[2] = { 'a' + 2 * i, 0 }; close (open (c, O_CREAT, 0644)); }
  DeleteFileA ("flink");
  if (!CreateSymbolicLinkW (L"flink", w, 2)) printf ("CreateSymbolicLinkW: %lu\n", GetLastError ());
  errno = 0; r = lstat ("flink", &s); printf ("   lstat: %d, %s\n", r, strerror (errno)); int bad = r != 0;
  errno = 0; for (d = opendir ("."); (e = readdir (d)); n++) printf ("   %s\n", e->d_name);
  printf ("   readdir: %d entries, then %s\n", n, strerror (errno)); bad |= n != 8;
  puts (bad ? "BUG: a native symlink with a target of 4200 bytes gives EFAULT, or hides other files, expected success or ENAMETOOLONG" : "ok");
  DeleteFileA ("flink");
  return 0;
}
