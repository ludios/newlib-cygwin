/* /proc/self/fd/N/LINK, where N is an open directory and LINK a relative symlink in it:
   resolved correctly or not, depending on the length of the directory's name.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
static int bad;
static void try (const char *dir, const char *sub)
{
  char b[300], c[100] = "";
  mkdir (dir, 0755);
  snprintf (b, sizeof b, "%s/real", dir); mkdir (b, 0755);
  snprintf (b, sizeof b, "%s/real/file", dir);
  int f = open (b, O_CREAT | O_WRONLY | O_TRUNC, 0644); write (f, "data", 4); close (f);
  snprintf (b, sizeof b, "%s/link", dir); unlink (b); if (symlink ("real", b)) perror ("symlink");
  snprintf (b, sizeof b, "%s/flink", dir); unlink (b); if (symlink ("real/file", b)) perror ("symlink");
  int fd = open (dir, O_RDONLY);
  snprintf (b, sizeof b, "/proc/self/fd/%d/%s", fd, sub);
  errno = 0;
  f = open (b, O_RDONLY);
  int e = errno;
  if (f >= 0) { read (f, c, 99); close (f); }
  if (f < 0 || strcmp (c, "data")) bad = 1, printf ("   directory %s: open (%s) = %d, %s, read '%s'\n", dir, b, f, strerror (e), c);
  else printf ("   directory %s: open (%s) works\n", dir, b);
  close (fd);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("/q", "flink"); try ("/q", "link/file"); try ("/q", "real/file");
  try ("/tmp/a_directory_with_a_rather_long_name", "flink");
  try ("/tmp/a_directory_with_a_rather_long_name", "link/file");
  try ("/tmp/a_directory_with_a_rather_long_name", "real/file");
  puts (bad ? "BUG: symlinks below /proc/self/fd/N aren't found, expected: all open() calls work" : "ok");
  return 0;
}
