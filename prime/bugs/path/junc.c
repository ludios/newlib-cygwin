/* A file below a junction whose real path has more than 4095 characters */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/cygwin.h>
#include <windows.h>
int main (int argc, char **argv)
{
  char d[251]; int i, n = argc > 1 ? atoi (argv[1]) : 18, st, t;
  setvbuf (stdout, NULL, _IONBF, 0); setbuf (stderr, NULL);
  memset (d, 'd', 250); d[250] = 0;
  mkdir ("jreal", 0755); system ("/cygdrive/c/Windows/System32/cmd.exe /c mklink /J junc jreal"); 
  static char p[40000] = "/test/junc", r[40000]; getcwd (r, 40000); strcat (r, "/jreal");
  chdir ("jreal");
  for (i = 0; i < n; i++) { if (mkdir (d, 0755) && errno != EEXIST) perror ("mkdir"); if (chdir (d)) perror ("chdir"); strcat (strcat (p, "/"), d); }
  close (open ("file", O_CREAT, 0644)); strcat (p, "/file"); chdir ("/test");
  int pid = fork ();
  if (!pid) { struct stat s; errno = 0; int r = stat (p, &s); printf ("   path of %zu characters: stat: %d, %s\n", strlen (p), r, strerror (errno)); _exit (0); }
  for (t = 0; t < 100 && waitpid (-1, &st, WNOHANG) == 0; t++) usleep (100000);
  if (t == 100) printf ("BUG: hangs\n"), TerminateProcess (OpenProcess (PROCESS_TERMINATE, 0, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid)), 1);
  else if (st) printf ("BUG: status 0x%x\n", st);
  else puts ("ok");
  return 0;
}
