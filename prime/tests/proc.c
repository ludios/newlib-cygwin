/* proc.c: test what can be read about processes in /proc, while they do
   something else, and that this does no harm */

#include "test.h"
#ifdef __CYGWIN__
#include <malloc.h>
#include <winternl.h>
#endif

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

/* As if another thread changed the environment right now */
static void
have_bad_environment (void *arg UNUSED)
{
  static char *bad[] = { "A=B", NULL, NULL };
  bad[1] = invalid;
  environ = bad;
  wait_for_signals (NULL);
}

FIX (bad_environment, 15, "/proc/PID/environ of a program with a broken one")
{
  pid_t child = start_child (have_bad_environment, NULL);
  sleep_ms (200);
  read_proc (child, "environ");
  read_proc (child, "environ");
  CHECK (waitpid (child, NULL, WNOHANG) == 0);
  CHECK (can_be_killed (child));
}

#ifdef __CYGWIN__
extern char **__argv;

static void
have_no_arguments (void *arg UNUSED)
{
  __argv[0] = NULL;
  wait_for_signals (NULL);
}

FIX (null_argument, 15, "/proc/PID/cmdline if main() has deleted an argument")
{
  pid_t child = start_child (have_no_arguments, NULL);
  sleep_ms (200);
  read_proc (child, "cmdline");
  read_proc (child, "cmdline");
  CHECK (waitpid (child, NULL, WNOHANG) == 0);
  CHECK (can_be_killed (child));
}
#endif

static void
change_variable (void *arg UNUSED)
{
  static char value[300000];
  for (unsigned i = 0;; i++)
    {
      memset (value, 'v', sizeof value);
      value[i * 7919 % 290000 + 5000] = 0;
      CHECK (setenv ("CHANGING", value, 1) == 0);
    }
}

/* What bash does */
static void
change_environ (void *arg UNUSED)
{
  enum { COUNT = 40000 };
  char **old = NULL;
  for (;;)
    {
      char **new = malloc (COUNT * sizeof *new);
      CHECK (new);
      for (int i = 0; i < COUNT - 1; i++)
	{
	  new[i] = "A=B";
	}
      new[COUNT - 1] = NULL;
      environ = new;
      free (old);
      old = new;
    }
}

FIX (changing_environment, 30, "/proc/PID/environ while it changes")
{
  static void (*const change[]) (void *) = { change_variable, change_environ };
  for (int i = 0; i < 2; i++)
    {
      pid_t child = start_child (change[i], NULL);
      int reads = 0, empty = 0;
      sleep_ms (200);
      for (double end = now () + 1000; now () < end; reads++)
	{
	  empty += read_proc (child, "environ") < 100;
	}
      CHECK (waitpid (child, NULL, WNOHANG) == 0);
      CHECK (can_be_killed (child));
      /* If all of it is replaced all the time, one can't expect anything. */
      CHECK (reads > 0 && (empty == 0 || i == 1));
    }
}

#ifdef __CYGWIN__
/* Return whether contents contains a variable. */
static bool
has_variable (const char *variable, ssize_t length)
{
  for (char *s = contents; s < contents + length; s += strlen (s) + 1)
    {
      if (strncmp (s, variable, strlen (variable)) == 0)
	{
	  return true;
	}
    }
  return false;
}

/* Return whether symlink() makes a shortcut, as it does with
   CYGWIN=winsymlinks:lnk. */
static bool
makes_shortcut (void)
{
  struct stat st;
  CHECK (symlink ("nowhere", "link") == 0);
  bool result = lstat ("link.lnk", &st) == 0;
  CHECK (unlink ("link") == 0);
  return result;
}

static long
used_memory (void)
{
  struct mallinfo info = mallinfo ();
  return info.uordblks + info.hblkhd;
}

/* Change the environment of a Windows program. */
static void
set_environment (pid_t pid, const void *block, size_t size)
{
  PROCESS_BASIC_INFORMATION info;
  void *parameters, *copy;
  HANDLE process = OpenProcess (PROCESS_ALL_ACCESS, FALSE, cygwin_internal
				(CW_CYGWIN_PID_TO_WINPID, pid));
  CHECK (process);
  CHECK (NtQueryInformationProcess (process, ProcessBasicInformation, &info,
				    sizeof info, NULL) == 0);
  CHECK (ReadProcessMemory (process, &info.PebBaseAddress->ProcessParameters,
			    &parameters, sizeof parameters, NULL));
  CHECK (copy = VirtualAllocEx (process, NULL, size, MEM_COMMIT,
				PAGE_READWRITE));
  CHECK (WriteProcessMemory (process, copy, block, size, NULL));
  /* winternl.h doesn't have this member of RTL_USER_PROCESS_PARAMETERS. */
  CHECK (WriteProcessMemory (process, (char *) parameters + 0x80, &copy,
			     sizeof copy, NULL));
  CHECK (CloseHandle (process));
}

FIX (native_environment, 20, "/proc/PID/environ of a Windows program")
{
  int input[2];
  CHECK (pipe (input) == 0);
  CHECK (!makes_shortcut ());
  pid_t child = fork ();
  CHECK (child >= 0);
  if (child == 0)
    {
      CHECK (setenv ("CYGWIN", "winsymlinks:lnk", 1) == 0);
      CHECK (setenv ("Variable", "b\u00e4r", 1) == 0);
      CHECK (unsetenv ("TERM") == 0);
      dup2 (input[0], 0);
      dup2 (open ("/dev/null", O_WRONLY), 1);
      execl ("/cygdrive/c/Windows/System32/cmd.exe", "cmd", NULL);
      _exit (FAILED);
    }
  /* It waits for input.  Before its name is there, this would be the
     environment of the process that starts it. */
  do
    {
      sleep_ms (10);
      read_proc (child, "winexename");
    }
  while (!strstr (contents, "cmd.exe"));
  ssize_t length = read_proc (child, "environ");
  CHECK (has_variable ("CYGWIN=winsymlinks:lnk", length));
  CHECK (has_variable ("Variable=b\u00e4r", length));
  CHECK (has_variable ("PATH=", length));
  CHECK (!makes_shortcut ());
  CHECK (!has_variable ("TERM=", length));

  long before = used_memory ();
  for (int i = 0; i < 20; i++)
    {
      CHECK (read_proc (child, "environ") == length);
    }
  CHECK (used_memory () - before < 20000);

  /* A surrogate alone isn't a character. */
  set_environment (child, L"A=B\0\xd83d\0\xd83d\0C=D\0", 13 * 2);
  CHECK (read_proc (child, "environ") == 8);
  CHECK (memcmp (contents, "A=B\0C=D", 8) == 0);
}
#endif
