/* Only the decimal PID without anything else names a directory in /proc.  */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  long pid = getpid ();
  const char *formats[] = { "/proc/0%ld", "/proc/+%ld", "/proc/ %ld" };
  char name[100];
  struct stat st;
  for (int i = 0; i < 4; i++)
    {
      if (i < 3)
	sprintf (name, formats[i], pid);
      else
	sprintf (name, "/proc/%ld", pid + (1L << 32));
      int r = stat (name, &st);
      printf ("%s: stat (\"%s\") returns %d in process %ld, expected -1 and ENOENT\n", r ? "ok" : "BUG", name, r, pid);
    }
}
