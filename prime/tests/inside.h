/* inside.h: for tests that need a Cygwin of their own, e.g. with another
   /etc/passwd

   What INSIDE (name) defines runs there when the test calls
   run_inside ("name"). */

#include "test.h"

#ifdef __CYGWIN__

/* The exit status of a program that run_inside() has started, if all went well.
   It isn't 0, because that is what cmd.exe returns if a signal ended it. */
enum { PASSED = 3 };

/* Define what such a program does. */
#define INSIDE(name) \
  static void inside_##name (void); \
  static void __attribute__ ((constructor)) try_##name (void) \
  { \
    const char *inside = getenv ("INSIDE"); \
    if (inside && strcmp (inside, #name) == 0) \
      { \
	inside_##name (); \
	_exit (PASSED); \
      } \
  } \
  static void inside_##name (void)

/* Make a Cygwin of its own in the current directory, which is its root. */
static void
make_cygwin (void)
{
  CHECK (system ("mkdir bin etc && cp /bin/cygwin1.dll bin"
		 " && cp /proc/$PPID/exe bin/test.exe") == 0);
}

/* Start a program there.  cmd.exe does it, because two programs with different
   DLLs don't work together as parent and child, nor in the same console. */
static pid_t
start_inside (const char *command)
{
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (dup2 (open ("/dev/null", O_RDONLY), 0) == 0);
      execl (getenv ("COMSPEC"), "cmd.exe", "/c", command, NULL);
      _exit (FAILED);
    }
  return pid;
}

/* Call inside_NAME() there, and return its exit status. */
static int
status_inside (const char *name)
{
  int status;
  CHECK (setenv ("INSIDE", name, 1) == 0);
  pid_t pid = start_inside ("bin\\test.exe");
  CHECK (waitpid (pid, &status, 0) == pid);
  CHECK (WIFEXITED (status));
  return WEXITSTATUS (status);
}

static void
run_inside (const char *name)
{
  int status = status_inside (name);
  if (status == SKIPPED)
    {
      _exit (SKIPPED);
    }
  CHECK (status == PASSED);
}

#endif
