/* newgrp refuses the current primary group, if the token of the user doesn't
   list it as a group. That is always so for SYSTEM, and for users of Entra ID
   (AzureAD), whose primary group is their own SID.
   Run with ADMIN=1 CC_ARGS=-ladvapi32. Starts itself as SYSTEM, in a small
   Cygwin in /tmp/sys, whose files SYSTEM may read. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <unistd.h>
#include <grp.h>
#include <pwd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/cygwin.h>
#include <windows.h>
#include <tlhelp32.h>

static int
as_system (void)
{
  int fd = open ("/out", O_WRONLY | O_CREAT | O_TRUNC, 0666);
  dup2 (fd, 1);
  dup2 (fd, 2);
  struct passwd *pw = getpwuid (getuid ());
  printf ("uid %u (%s), primary group %u, in passwd %u\n", getuid (),
	  pw->pw_name, getgid (), pw->pw_gid);
  gid_t g[1000];
  int n = getgroups (1000, g), found = 0;
  for (int i = 0; i < n; ++i)
    found |= g[i] == getgid ();
  printf ("getgroups() lists the primary group: %s\n", found ? "yes" : "no");
  printf ("setgid (%u) = %d\n", getgid (), setgid (getgid ()));
  char gid[20];
  sprintf (gid, "%u", getgid ());
  int status;
  if (fork () == 0)
    {
      execl ("/bin/newgrp", "newgrp", gid, "/bin/primary", "true", NULL);
      _exit (127);
    }
  wait (&status);
  printf ("%s: \"newgrp %s true\", with the current and default primary group "
	  "%s: status %#x, expected 0\n", status ? "BUG" : "ok", gid, gid, status);
  return 0;
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    return strcmp (argv[1], "system") == 0 ? as_system () : 0;

  system ("rm -rf /tmp/sys; mkdir -p /tmp/sys/bin; cp /bin/cygwin1.dll "
	  "/bin/newgrp.exe /test/primary.exe /tmp/sys/bin; chmod -R 777 /tmp/sys");
  HANDLE tok, sys = NULL, dup = NULL;
  TOKEN_PRIVILEGES tp = { 1 };
  OpenProcessToken (GetCurrentProcess (), TOKEN_ALL_ACCESS, &tok);
  LookupPrivilegeValue (NULL, SE_DEBUG_NAME, &tp.Privileges[0].Luid);
  tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
  AdjustTokenPrivileges (tok, FALSE, &tp, 0, NULL, NULL);
  HANDLE snap = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
  PROCESSENTRY32W pe = { sizeof pe };
  for (BOOL ok = Process32FirstW (snap, &pe); ok; ok = Process32NextW (snap, &pe))
    if (!wcscasecmp (pe.szExeFile, L"winlogon.exe"))
      {
	HANDLE p = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
				pe.th32ProcessID);
	if (p && OpenProcessToken (p, TOKEN_QUERY | TOKEN_DUPLICATE, &sys))
	  break;
      }
  if (!sys || !DuplicateTokenEx (sys, TOKEN_ALL_ACCESS, NULL,
				 SecurityImpersonation, TokenPrimary, &dup))
    {
      printf ("no token of SYSTEM: %lu\n", GetLastError ());
      return 1;
    }
  wchar_t self[MAX_PATH], cmd[MAX_PATH + 40];
  cygwin_conv_path (CCP_POSIX_TO_WIN_W, "/tmp/sys/bin/primary.exe", self,
		    sizeof self);
  swprintf (cmd, MAX_PATH + 40, L"\"%ls\" system", self);
  STARTUPINFOW si = { sizeof si };
  PROCESS_INFORMATION pi;
  LookupPrivilegeValue (NULL, SE_ASSIGNPRIMARYTOKEN_NAME, &tp.Privileges[0].Luid);
  AdjustTokenPrivileges (dup, FALSE, &tp, 0, NULL, NULL);
  ImpersonateLoggedOnUser (dup);
  BOOL ok = CreateProcessAsUserW (dup, self, cmd, NULL, NULL, FALSE,
				  CREATE_NO_WINDOW, NULL, L"C:\\", &si, &pi);
  DWORD code = GetLastError ();
  RevertToSelf ();
  if (!ok)
    {
      printf ("CreateProcessAsUserW: %lu\n", code);
      return 1;
    }
  WaitForSingleObject (pi.hProcess, 15000);
  GetExitCodeProcess (pi.hProcess, &code);
  printf ("SYSTEM's process exits with %#lx\n", code);
  TerminateProcess (pi.hProcess, 1);
  system ("cat /tmp/sys/out; rm -rf /tmp/sys");
  return 0;
}
