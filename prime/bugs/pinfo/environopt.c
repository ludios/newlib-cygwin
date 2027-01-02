// Reading /proc/PID/environ of a native Windows program mustn't change anything here.
#include <windows.h>
#include <fcntl.h>
#include <malloc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static char buf[1 << 20];
static ssize_t get (const char *path)
{
  int fd = open (path, O_RDONLY);
  ssize_t n = 0, m;
  while ((m = read (fd, buf + n, sizeof buf - 1 - n)) > 0) n += m;
  close (fd);
  buf[n] = 0;
  return n;
}
static long cygheap_kib (void)
{
  long sum = 0;
  get ("/proc/self/maps");
  for (char *l = strtok (buf, "\n"); l; l = strtok (NULL, "\n"))
    {
      unsigned long a, b;
      if (sscanf (l, "%lx-%lx rw", &a, &b) == 2 && a >= 0x800000000 && a < 0xa00000000 && strstr (l, " rw")) sum += b - a;
    }
  return sum / 1024;
}
static int makes_lnk (void)	// does symlink() make NAME.lnk, as with CYGWIN=winsymlinks:lnk?
{
  unlink ("environopt-link");
  symlink ("nowhere", "environopt-link");
  int lnk = GetFileAttributesA ("environopt-link.lnk") != INVALID_FILE_ATTRIBUTES;
  unlink ("environopt-link");
  return lnk;
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      setenv ("CYGWIN", "winsymlinks:lnk", 1);
      int fd = open ("/dev/null", O_RDWR);
      dup2 (fd, 0); dup2 (fd, 1); dup2 (fd, 2);
      execl ("/cygdrive/c/Windows/System32/ping.exe", "ping", "-n", "60", "127.0.0.1", NULL);
      _exit (1);
    }
  sleep (1);
  char path[64];
  sprintf (path, "/proc/%d/environ", pid);
  int before = makes_lnk ();
  ssize_t n = get (path);
  int after = makes_lnk ();
  printf ("%s symlink() makes a .lnk file: %s before reading %s (%zd bytes), %s afterwards\n",
	  before != after ? "BUG" : "ok", before ? "yes" : "no", path, n, after ? "yes" : "no");
  struct mallinfo m = mallinfo ();
  long a = cygheap_kib (), ma = (m.uordblks + m.hblkhd) / 1024;
  for (int i = 0; i < 1000; i++) get (path);
  m = mallinfo ();
  long b = cygheap_kib (), mb = (m.uordblks + m.hblkhd) / 1024;
  printf ("%s reading it 1000 times: %ld KiB more in the cygheap, %ld KiB more in the heap\n", mb - ma + b - a > 500 ? "BUG" : "ok", b - a, mb - ma);
  kill (pid, SIGKILL);
  return 0;
}
