/* openat() etc. go by the name that the directory had when it was opened. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  system ("rm -rf dfd1 dfd2");
  mkdir ("dfd1", 0755);
  int fd = open ("dfd1", O_RDONLY | O_DIRECTORY);
  rename ("dfd1", "dfd2");
  mkdir ("dfd1", 0755);
  close (openat (fd, "new", O_CREAT | O_WRONLY, 0644));
  int right = !access ("dfd2/new", F_OK), wrong = !access ("dfd1/new", F_OK);
  printf ("%s: openat (fd, \"new\", O_CREAT) after renaming the directory made the file in %s, expected in the directory of fd\n", right ? "ok" : "BUG", right ? "the directory of fd" : wrong ? "ANOTHER directory with the old name" : "no directory");
  system ("rm -rf dfd1 dfd2");
  return 0;
}
