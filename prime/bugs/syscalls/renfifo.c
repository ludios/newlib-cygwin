/* rename() can't replace a FIFO. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("rf.fifo");
  close (open ("rf.file", O_CREAT | O_RDWR, 0644));
  if (mkfifo ("rf.fifo", 0600)) { perror ("mkfifo"); return 1; }
  int r = rename ("rf.file", "rf.fifo");
  printf ("%s: rename (file, existing FIFO) returned %d, %s, expected 0\n", r ? "BUG" : "ok", r, r ? strerror (errno) : "no error");
  unlink ("rf.file"); unlink ("rf.fifo");
  return 0;
}
