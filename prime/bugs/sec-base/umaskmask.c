/* New files get mode 0604 instead of 0644 in a directory whose inheritable
   entries are those of a Windows profile (C:\Users\NAME): SYSTEM,
   Administrators and the user. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <windows.h>
#include <sddl.h>

static int bad;
static void check (const char *what, const char *name, int expected)
{
  struct stat st;
  stat (name, &st);
  int m = st.st_mode & 07777;
  printf ("%s: %s: mode is %04o, expected %04o\n", m == expected ? "ok" : "BUG", what, m, expected);
}

int main (void)
{
  char buf[1000], sddl[1000], *sid;
  HANDLE tok;
  DWORD len;
  SECURITY_ATTRIBUTES sa = { sizeof sa };

  setvbuf (stdout, NULL, _IONBF, 0);
  OpenProcessToken (GetCurrentProcess (), TOKEN_QUERY, &tok);
  GetTokenInformation (tok, TokenUser, buf, sizeof buf, &len);
  ConvertSidToStringSidA (((TOKEN_USER *) buf)->User.Sid, &sid);
  sprintf (sddl, "D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FA;;;%s)", sid);
  ConvertStringSecurityDescriptorToSecurityDescriptorA (sddl, 1, &sa.lpSecurityDescriptor, NULL);
  system ("rm -rf umaskmask.d");
  if (!CreateDirectoryA ("umaskmask.d", &sa))
    return printf ("CreateDirectory: error %d\n", GetLastError ()), 1;
  umask (022);
  close (open ("umaskmask.d/f", O_CREAT | O_RDWR, 0666));
  check ("open (, O_CREAT, 0666) with umask 022", "umaskmask.d/f", 0644);
  mkdir ("umaskmask.d/d", 0777);
  check ("mkdir (, 0777) with umask 022", "umaskmask.d/d", 0755);
  close (open ("umaskmask.d/d/f", O_CREAT | O_RDWR, 0666));
  struct stat st; stat ("umaskmask.d/d/f", &st);
  printf ("for information: a file in that new directory has mode %04o\n", st.st_mode & 07777);
  system ("rm -rf umaskmask.d");
  return 0;
}
