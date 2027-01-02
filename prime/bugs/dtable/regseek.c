#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0); int st;
  if (!fork ()) { int fd = open ("/proc/registry/HKEY_CURRENT_USER", O_RDONLY); lseek (fd, 0, SEEK_SET); _exit (7); }
  wait (&st); printf ("%s: status %x, expected 700\n", st == 0x700 ? "ok" : "BUG", st);
}
