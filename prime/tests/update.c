/* update.c: What happens to running programs if cygwin1.dll is replaced?

   Windows allows to rename it then.  A child that such a program forks loads the
   new DLL, which can't go on where the parent is.  In upstream, it runs the
   program from the beginning if the two are different versions. */

#include "inside.h"

#ifdef __CYGWIN__

/* Return the number by which a DLL recognizes its own version's data for child
   processes.  This test is such a child. */
static DWORD
get_magic (void)
{
  STARTUPINFOA info;
  GetStartupInfoA (&info);
  CHECK (info.cbReserved2 > 4 * sizeof (DWORD));
  const DWORD *child_info = (const DWORD *) info.lpReserved2;
  CHECK (child_info[2] == 0xaf00fa64);	/* PROC_MAGIC_GENERIC */
  return child_info[3];
}

/* Make the file TO, a copy of cygwin1.dll that looks like another version. */
static void
make_other_version (const char *to)
{
  static char dll[1 << 23];
  DWORD magic = get_magic (), other = magic + 1;
  int found = 0;
  int fd = open ("/bin/cygwin1.dll", O_RDONLY);
  ssize_t size = read (fd, dll, sizeof dll);
  CHECK (size > 0 && size < (ssize_t) sizeof dll && close (fd) == 0);
  for (ssize_t i = 0; i + (ssize_t) sizeof magic <= size; i++)
    {
      if (memcmp (dll + i, &magic, sizeof magic) == 0)
	{
	  memcpy (dll + i, &other, sizeof other);
	  found++;
	}
    }
  CHECK (found > 0);
  fd = open (to, O_WRONLY | O_CREAT | O_EXCL, 0755);
  CHECK (write (fd, dll, size) == size && close (fd) == 0);
}

/* Count how often this was called, in all processes. */
static int
count_starts (void)
{
  struct stat st;
  int fd = open ("/starts", O_WRONLY | O_CREAT | O_APPEND, 0600);
  CHECK (write (fd, "x", 1) == 1 && fstat (fd, &st) == 0 && close (fd) == 0);
  return st.st_size;
}

static void
do_nothing (void *arg UNUSED)
{
}

/* Put another cygwin1.dll next to this program, where no DLL is, so that a
   child loads that one.  Call fork(), which has to fail with ERROR, and take it
   away again. */
static void
fork_with_other_version (int error)
{
  CHECK (rename ("/other.dll", "/bin/cygwin1.dll") == 0);
  CHECK (fork () == -1 && errno == error);
  CHECK (count_starts () == 2);
  CHECK (rename ("/bin/cygwin1.dll", "/other.dll") == 0);
}

INSIDE (renamed)
{
  CHECK (count_starts () == 1);
  CHECK (access ("/other.dll", F_OK) == 0);	/* This isn't a real Cygwin. */
  CHECK (succeeds (start_child (do_nothing, NULL)));
  CHECK (rename ("/bin/cygwin1.dll", "/bin/cygwin1-old.dll") == 0);
  fork_with_other_version (ENOMEM);
  CHECK (rename ("/bin/cygwin1-old.dll", "/bin/cygwin1.dll") == 0);
  CHECK (succeeds (start_child (do_nothing, NULL)));
}

FIX (renamed, 20, "fork() fails if cygwin1.dll was replaced")
{
  make_cygwin ();
  make_other_version ("other.dll");
  run_inside ("renamed");
}

INSIDE (shadowed)
{
  CHECK (count_starts () == 1);
  CHECK (succeeds (start_child (do_nothing, NULL)));
  fork_with_other_version (EAGAIN);
  CHECK (succeeds (start_child (do_nothing, NULL)));
}

/* The DLL of the parent comes from the PATH and keeps its name, so the parent
   doesn't notice anything.  The child has to, as with a parent that uses a DLL
   without this fix. */
FIX (shadowed, 20, "a child ends if its parent uses another cygwin1.dll")
{
  int status;
  make_cygwin ();
  make_other_version ("other.dll");
  CHECK (mkdir ("old", 0755) == 0);
  CHECK (rename ("bin/cygwin1.dll", "old/cygwin1.dll") == 0);
  CHECK (setenv ("INSIDE", "shadowed", 1) == 0);
  pid_t pid = start_inside ("set PATH=old;%PATH%&& bin\\test.exe");
  CHECK (waitpid (pid, &status, 0) == pid);
  CHECK (WIFEXITED (status) && WEXITSTATUS (status) == PASSED);
}

#endif
