/* spawn.c: start programs with exec(), spawn(), popen() and system()

   What they do with descriptors is in descriptors.c, and the arguments that
   Cygwin's programs get from Windows programs are in cmdline.c.  */

#include "test.h"

#ifdef __CYGWIN__
#include <process.h>
#endif

#ifdef __CYGWIN__

/* Create an executable file. */
static void
write_program (const char *name, const char *text)
{
  FILE *file = fopen (name, "w");
  CHECK (file && fputs (text, file) >= 0 && fclose (file) == 0);
  CHECK (chmod (name, 0755) == 0);
}

static bool
is_impersonated (void)
{
  HANDLE token;
  if (!OpenThreadToken (GetCurrentThread (), TOKEN_QUERY, TRUE, &token))
    {
      return false;
    }
  CloseHandle (token);
  return true;
}

FIX (keep_user, 20, "after seteuid(), a process is still that user when it has"
     " started a program")
{
  HANDLE token, restricted;
  char *args[] = { "invalid", NULL };
  CHECK (OpenProcessToken (GetCurrentProcess (), TOKEN_ALL_ACCESS, &token));
  CHECK (CreateRestrictedToken (token, DISABLE_MAX_PRIVILEGE, 0, NULL, 0, NULL,
				0, NULL, &restricted));
  /* Let seteuid() switch to this token, as sshd and su do with one of another
     user. */
  cygwin_internal (CW_SET_EXTERNAL_TOKEN, restricted, CW_TOKEN_RESTRICTED);
  CHECK (seteuid (getuid ()) == 0);
  CHECK (is_impersonated ());

  CHECK (pclose (popen ("true", "r")) == 0);
  CHECK (is_impersonated ());
  CHECK (system ("true") == 0);
  CHECK (is_impersonated ());
  CHECK (succeeds (spawnl (_P_NOWAIT, "/bin/true", "true", NULL)));
  CHECK (is_impersonated ());

  /* Windows refuses to run this. */
  char program[4096] = "MZ";
  program[0x18] = 0x40;
  program[0x3c] = 0x80;
  int fd = open ("invalid.exe", O_CREAT | O_WRONLY, 0755);
  CHECK (write (fd, program, sizeof program) == sizeof program);
  CHECK (close (fd) == 0);
  CHECK (execv ("./invalid.exe", args) == -1);
  CHECK (is_impersonated ());
}

FIX (not_in_path, 10, "spawnlp() doesn't look for a program in the current"
     " directory")
{
  const char *args[] = { "program", NULL };
  write_program ("program", "#!/bin/sh\nexit 7\n");
  CHECK (spawnl (_P_WAIT, "./program", "program", NULL) == 7 << 8);
  CHECK (spawnvp (_P_WAIT, "program", args) == -1 && errno == ENOENT);
  CHECK (spawnlp (_P_WAIT, "program", "program", NULL) == -1
	 && errno == ENOENT);
  CHECK (spawnlpe (_P_WAIT, "program", "program", NULL, environ) == -1
	 && errno == ENOENT);

  CHECK (setenv ("PATH", "/bin:.", 1) == 0);
  CHECK (spawnlp (_P_WAIT, "program", "program", NULL) == 7 << 8);
  CHECK (spawnlpe (_P_WAIT, "program", "program", NULL, environ) == 7 << 8);
}

#endif
