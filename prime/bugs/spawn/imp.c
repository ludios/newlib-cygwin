/* A process that switched its user must still run as that user after popen(),
   system() and a failed exec. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <spawn.h>
#include <process.h>
#include <sys/cygwin.h>
#include <windows.h>

extern char **environ;

static int impersonated (void)
{
  HANDLE t;
  if (!OpenThreadToken (GetCurrentThread (), TOKEN_QUERY, TRUE, &t))
    return 0;
  CloseHandle (t);
  return 1;
}

static int can_write (void)
{
  int fd = open ("/cygdrive/c/Windows/System32/drivers/etc/hosts", O_WRONLY);
  if (fd < 0)
    return 0;
  close (fd);
  return 1;
}

static void check (const char *what)
{
  int i = impersonated (), w = can_write ();
  printf ("%s after %s: impersonated %d (expected 1), may write a file of the administrators: %d (expected 0)\n",
	  i && !w ? "ok " : "BUG", what, i, w);
  /* restore */
  cygwin_internal (CW_SYNC_WINENV);
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HANDLE tok, rtok;
  printf ("before: may write %d\n", can_write ());
  if (!OpenProcessToken (GetCurrentProcess (), TOKEN_ALL_ACCESS, &tok))
    return printf ("OpenProcessToken %lu\n", GetLastError ()), 1;
  SID_IDENTIFIER_AUTHORITY nt = {SECURITY_NT_AUTHORITY};
  PSID admins;
  AllocateAndInitializeSid (&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0,0,0,0,0,0, &admins);
  SID_AND_ATTRIBUTES dis = { admins, 0 };
  if (!CreateRestrictedToken (tok, DISABLE_MAX_PRIVILEGE, 1, &dis, 0, NULL, 0, NULL, &rtok))
    return printf ("CreateRestrictedToken %lu\n", GetLastError ()), 1;
  cygwin_internal (CW_SET_EXTERNAL_TOKEN, rtok, CW_TOKEN_RESTRICTED);
#define SWITCH() if (seteuid (getuid ())) return printf ("seteuid: %s\n", strerror (errno)), 1
  SWITCH ();
  check ("seteuid()");
  FILE *f = popen ("true", "r");
  if (!f) printf ("popen: %s\n", strerror (errno)); else pclose (f);
  check ("popen()");
  SWITCH ();
  printf ("system: %d\n", system ("true"));
  check ("system()");
  SWITCH ();
  pid_t p = fork ();
  if (!p) _exit (0);
  waitpid (p, NULL, 0);
  check ("fork()");
  SWITCH ();
  /* not a valid program */
  int fd = open ("/tmp/bad.exe", O_CREAT | O_WRONLY | O_TRUNC, 0755);
  char buf[4096] = "MZ"; buf[0x18] = 0x40; buf[0x3c] = (char) 0x80;
  write (fd, buf, sizeof buf); close (fd);
  char *av[] = { "bad", NULL };
  execv ("/tmp/bad.exe", av);
  printf ("execv: %s\n", strerror (errno));
  check ("a failed execv()");
  return 0;
}
