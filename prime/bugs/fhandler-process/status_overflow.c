/* Reading /proc/PID/status of a program whose name has more than about 20
   characters writes beyond the buffer, into the next block of the DLL's heap. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define LONGNAME "program_with_a_name_of_47_characters_0123456789"

static char buf[4096];
static int len;

static void
read_status (pid_t pid)
{
  char path[64];
  sprintf (path, "/proc/%d/status", pid);
  int fd = open (path, O_RDONLY);
  len = read (fd, buf, sizeof buf - 1);
  close (fd);
}

static void
child (pid_t pid, int do_read)
{
  /* Files with long names, whose strings are as long as the status. */
  char name[400];
  int fd[32], i;
  for (i = 0; i < 32; i++)
    {
      sprintf (name, "/tmp/%0150d/%0150d/%0*d", 1, 2, 45, i);
      fd[i] = open (name, O_RDWR | O_CREAT, 0600);
      if (fd[i] < 0)
	{
	  printf ("open: %s\n", strerror (errno));
	  _exit (99);
	}
    }
  for (i = 0; i < 32; i += 2)
    close (fd[i]);
  if (do_read)
    {
      read_status (pid);
      printf ("%d bytes from /proc/%d/status, %.60s...\n", len, pid, buf);
    }
  for (i = 1; i < 32; i += 2)
    close (fd[i]);
  for (i = 0; i < 32; i++)
    open ("/dev/null", O_RDWR);
  execl ("/bin/sh", "sh", "-c", "exit 0", NULL);
  _exit (98);
}

static int
run (pid_t other, int do_read)
{
  int status = -1, i;
  pid_t pid = fork ();
  if (!pid)
    child (other, do_read);
  for (i = 0; i < 50 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i == 50)
    {
      printf ("the child hangs\n");
      kill (pid, SIGKILL);
    }
  return status;
}

int
main (int argc, char **argv)
{
  char name[400];
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      pause ();
      return 0;
    }
  mkdir ("/tmp", 01777);
  sprintf (name, "/tmp/%0150d", 1); mkdir (name, 0700);
  sprintf (name, "/tmp/%0150d/%0150d", 1, 2); mkdir (name, 0700);
  sprintf (name, "cp '%s' /tmp/" LONGNAME ".exe 2> /dev/null || cp '%s.exe' /tmp/" LONGNAME ".exe", argv[0], argv[0]);
  system (name);
  pid_t other = fork ();
  if (!other)
    {
      execl ("/tmp/" LONGNAME ".exe", LONGNAME, "1", NULL);
      _exit (1);
    }
  usleep (1000000);
  int without = run (other, 0), with = run (other, 1);
  printf ("%s: status of the child without reading: %#x, with it: %#x, expected 0\n",
	  with ? "BUG" : "ok", without, with);
  kill (other, SIGKILL);
  _exit (0);
}
