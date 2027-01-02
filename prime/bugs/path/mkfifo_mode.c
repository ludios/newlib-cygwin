/* The permissions of new FIFOs and device files */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <fcntl.h>
int main (void)
{
  struct stat s; int bad = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/tmp/fifomode", 0755); chdir ("/tmp/fifomode");
  umask (077); unlink ("f1"); mkfifo ("f1", 0666); stat ("f1", &s); printf ("   umask 077, mkfifo (..., 0666): mode 0%o\n", s.st_mode & 07777); bad |= (s.st_mode & 0777) != 0600;
  umask (022); unlink ("f2"); mkfifo ("f2", 0600); stat ("f2", &s); printf ("   umask 022, mkfifo (..., 0600): mode 0%o\n", s.st_mode & 07777); bad |= (s.st_mode & 0777) != 0600;
  unlink ("f3"); close (open ("f3", O_CREAT, 0666)); stat ("f3", &s); printf ("   umask 022, open (..., 0666): mode 0%o\n", s.st_mode & 07777);
  unlink ("f2");
  puts (bad ? "BUG: mkfifo() makes a FIFO that everybody can read and write, expected mode 0600 both times" : "ok");
  return 0;
}
