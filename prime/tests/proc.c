/* proc.c: test what can be read about processes in /proc, while they do
   something else, and that this does no harm */

#include "test.h"
static char contents[1 << 22];

/* Read /proc/PID/NAME into contents, and return its length. */
static ssize_t
read_proc (pid_t pid, const char *name)
{
  char path[50];
  ssize_t length = 0, count;
  snprintf (path, sizeof path, "/proc/%d/%s", pid, name);
  int fd = open (path, O_RDONLY);
  CHECK (fd >= 0);
  while ((count = read (fd, contents + length, sizeof contents - 1 - length))
	 > 0)
    {
      length += count;
    }
  CHECK (count == 0 && close (fd) == 0);
  contents[length] = 0;
  return length;
}

static void
wait_for_signals (void *arg UNUSED)
{
  for (;;)
    {
      pause ();
    }
}

/* Cygwin keeps the names of open files in a heap of its own.  If something
   writes beyond a block there, or frees one twice, either a name is wrong, or
   this process ends. */
static void
check_names_of_files (void)
{
  enum { COUNT = 40 };
  int fds[COUNT];
  for (int i = 0; i < COUNT; i++)
    {
      char name[20];
      snprintf (name, sizeof name, "file%d", i);
      fds[i] = open (name, O_RDWR | O_CREAT, 0600);
      CHECK (fds[i] >= 0);
    }
  for (int i = 0; i < COUNT; i++)
    {
      char link[50], path[PATH_MAX], name[20];
      snprintf (link, sizeof link, "/proc/self/fd/%d", fds[i]);
      ssize_t length = readlink (link, path, sizeof path - 1);
      CHECK (length > 0);
      path[length] = 0;
      snprintf (name, sizeof name, "/file%d", i);
      CHECK (strcmp (strrchr (path, '/'), name) == 0);
    }
  for (int i = 0; i < COUNT; i++)
    {
      CHECK (close (fds[i]) == 0);
    }
}

FIX (file_as_directory, 10, "/proc/PID/fd/N/x doesn't exist if N is a file")
{
  int fd = open ("/dev/null", O_RDWR);
  CHECK (fd >= 0);
  pid_t child = start_child (wait_for_signals, NULL);
  char path[50];
  struct stat st;
  snprintf (path, sizeof path, "/proc/%d/fd/%d/x", child, fd);
  CHECK (stat (path, &st) == -1 && errno == ENOTDIR);
  check_names_of_files ();
}

enum { LONG_NAMES = 32 };

/* Open files whose names have about 350 characters, as many as a status. */
static void
open_long_names (int *fds)
{
  for (int i = 0; i < LONG_NAMES; i++)
    {
      char name[400];
      snprintf (name, sizeof name, "%0150d/%0150d/%030d", 0, 0, i);
      fds[i] = open (name, O_RDWR | O_CREAT, 0600);
      CHECK (fds[i] >= 0);
    }
}

FIX (status_of_long_name, 20, "/proc/PID/status of a program with a long name")
{
#define NAME "program_with_a_name_of_47_characters_0123456789"
  int input[2], output[2];
  CHECK (pipe (input) == 0 && pipe (output) == 0);
  CHECK (system ("cp /bin/sh " NAME ".exe") == 0);
  pid_t child = fork ();
  CHECK (child >= 0);
  if (child == 0)
    {
      dup2 (input[0], 0);
      dup2 (output[1], 1);
      execl (NAME ".exe", NAME, "-c", "echo; read line", NULL);
      _exit (FAILED);
    }
  CHECK (readable (output[0], 10000));

  char directory[400];
  snprintf (directory, sizeof directory, "%0150d", 0);
  CHECK (mkdir (directory, 0700) == 0);
  snprintf (directory, sizeof directory, "%0150d/%0150d", 0, 0);
  CHECK (mkdir (directory, 0700) == 0);

  /* Get the buffer for the status between the names of files, then use all
     memory around it again. */
  int fds[LONG_NAMES];
  open_long_names (fds);
  for (int i = 0; i < LONG_NAMES; i += 2)
    {
      CHECK (close (fds[i]) == 0);
    }
  read_proc (child, "status");
  CHECK (strncmp (contents, "Name:\t", 6) == 0);
  CHECK (strstr (contents, "\nSigIgn:"));
  for (int i = 1; i < LONG_NAMES; i += 2)
    {
      CHECK (close (fds[i]) == 0);
    }
  open_long_names (fds);
  check_names_of_files ();
}
