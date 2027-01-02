/* partition_to_label_or_uuid () opens the volume for asynchronous I/O, but
   without SYNCHRONIZE.  If NTFS can't answer FSCTL_GET_NTFS_VOLUME_DATA at once,
   because the volume is busy, DeviceIoControl () can't wait for the answer and
   fails with "access denied". Then the link of the NTFS volume gets another
   name, and Windows later writes the result to the abandoned stack frame. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define DIRNAME "/dev/disk/by-uuid"

static void
list (char *buf)
{
  DIR *dir = opendir (DIRNAME);
  struct dirent *de;
  *buf = 0;
  if (!dir)
    {
      sprintf (buf, "opendir: %s", strerror (errno));
      return;
    }
  while ((de = readdir (dir)))
    if (de->d_name[0] != '.')
      strcat (strcat (buf, " "), de->d_name);
  closedir (dir);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  /* Create and delete files all the time, so that the volume is busy. */
  pid_t kids[4];
  for (int i = 0; i < 4; i++)
    if (!(kids[i] = fork ()))
      for (;;)
	{
	  char name[50];
	  sprintf (name, "uuid%d", i);
	  int fd = open (name, O_CREAT | O_RDWR, 0600);
	  write (fd, name, 50);
	  if (i == 0)
	    ftruncate (fd, 10000000);
	  close (fd);
	  unlink (name);
	}
  char first[4096], now[4096];
  int tries = 0, wrong = 0;
  list (first);
  time_t end = time (NULL) + (argc > 1 ? atoi (argv[1]) : 20);
  while (time (NULL) < end)
    {
      tries++;
      list (now);
      if (strcmp (first, now) && wrong++ < 5)
	printf ("usual names:%s\nnames now:  %s\n", first, now);
    }
  for (int i = 0; i < 4; i++)
    {
      kill (kids[i], SIGKILL);
      waitpid (kids[i], NULL, 0);
    }
  system ("rm -f uuid?");
  if (wrong)
    printf ("BUG: %d of %d listings of " DIRNAME " had other names, expected"
	    " always the same\n", wrong, tries);
  else
    printf ("ok (%d listings)\n", tries);
  return 0;
}
