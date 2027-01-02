/* An old-style Cygwin symlink whose file doesn't end with a NUL byte */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <windows.h>
int main (int argc, char **argv)
{
  char b[5000]; struct stat st; int r;
  setvbuf (stdout, NULL, _IONBF, 0);
  SetFileAttributesA ("old", FILE_ATTRIBUTE_NORMAL); DeleteFileA ("old");
  int fd = open ("old", O_CREAT | O_WRONLY | O_BINARY, 0644); write (fd, "!<symlink>foo", 13); close (fd); SetFileAttributesA ("old", FILE_ATTRIBUTE_SYSTEM);
  for (int i = 0; i < 3; i++) {
  if (i == 1) symlink ("a_long_symlink_target_a_long_symlink_target_a_long_symlink_target", "l"), SetFileAttributesA ("old", FILE_ATTRIBUTE_SYSTEM), readlink ("l", b, 5000);
  if (i == 2) { stat ("/usr/bin/../lib/../bin/../lib/something", &st); DIR *d = opendir ("/usr/bin"); readdir (d); closedir (d); }
  memset (b, 0, sizeof b); errno = 0; r = readlink ("old", b, 5000); printf ("   readlink: %d '%s' %s\n", r, b, strerror (errno)); }
  puts (strcmp (b, "foo") ? "BUG: the target of an old symlink file without a NUL byte at the end gets old bytes of a buffer appended, expected 'foo'" : "ok");
  SetFileAttributesA ("old", FILE_ATTRIBUTE_NORMAL); DeleteFileA ("old"); return 0;
}
