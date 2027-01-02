/* lseek() to a negative position succeeds, and read() then returns memory before the buffer. */
#include "common.h"
static void try (const char *path)
{
  unsigned char b[30];
  int fd = open (path, O_RDONLY);
  errno = 0;
  long pos = lseek (fd, -30, SEEK_SET);
  printf ("%s: %s: lseek (-30) = %ld, %s, expected -1, EINVAL\n", pos == -1 && errno == EINVAL ? "ok" : "BUG", path, pos, strerror (errno));
  if (pos == -1)
    return;
  int n = read (fd, b, sizeof b);
  printf ("   read() = %d, bytes:", n);
  for (int i = 0; i < n; i++)
    printf (" %02x", b[i]);
  puts ("");
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  make ("/lseekneg", 4, 64, 0);
  try ("/dev/mqueue/lseekneg");
  try ("/proc/version");
  mq_unlink ("/lseekneg");
}
