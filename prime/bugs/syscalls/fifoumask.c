/* mkfifo() and mknod() ignore the umask. */
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat st;
  unlink ("fu.fifo");
  umask (077);
  if (mkfifo ("fu.fifo", 0666) || stat ("fu.fifo", &st)) { perror ("fu.fifo"); return 1; }
  printf ("%s: mkfifo (0666) with umask 077 makes mode 0%o, expected 0600\n", (st.st_mode & 0777) == 0600 ? "ok" : "BUG", st.st_mode & 0777);
  unlink ("fu.fifo");
  return 0;
}
