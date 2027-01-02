/* pread() on a stdin that a Windows program, here cmd.exe, has redirected from
   a file whose data isn't in the cache of Windows */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <windows.h>
#define MB (1L << 20)
static char buf[MB];
int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      for (long i = 1; i < 32; i += 5)
	{
	  memset (buf, 0xee, MB);
	  ssize_t res = pread (0, buf, MB, i * MB);
	  char now = buf[MB - 1];
	  usleep (300000);
	  if (res != MB || now != i)
	    {
	      printf ("BUG: pread() returned %zd, and the last byte was 0x%02x, 0.3 s later 0x%02x; expected %ld and 0x%02x at once\n",
		      res, now & 0xff, buf[MB - 1] & 0xff, MB, (int) i);
	      return 0;
	    }
	}
      printf ("ok: each pread() returned %ld and the right data\n", MB);
      return 0;
    }
  int fd = open ("big.dat", O_CREAT | O_RDWR | O_TRUNC, 0644);
  for (int i = 0; i < 32; i++)
    {
      memset (buf, i, MB);
      write (fd, buf, MB);
    }
  fsync (fd);
  close (fd);
  /* This empties the cache. */
  CloseHandle (CreateFileA ("big.dat", GENERIC_READ, 7, NULL, OPEN_EXISTING,
			    FILE_FLAG_NO_BUFFERING, NULL));
  system ("/cygdrive/c/windows/system32/cmd.exe /c \"stdin_pread.exe x < big.dat\"");
  unlink ("big.dat");
  return 0;
}
