/* A file that a Windows program creates in a setgid directory gets the setgid
   bit, as it inherits the "NULL SID" entry of the directory. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>

int main ()
{
  struct stat st, sd;

  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("setgidfile.d/f"); rmdir ("setgidfile.d");
  mkdir ("setgidfile.d", 0755);
  chmod ("setgidfile.d", 02755);
  stat ("setgidfile.d", &sd);
  system ("/cygdrive/c/Windows/System32/cmd.exe /c 'echo x > setgidfile.d\\f'");
  stat ("setgidfile.d/f", &st);
  printf ("%s: directory %04o, file %04o (expected: a file without 02000)\n", st.st_mode & S_ISGID ? "BUG" : "ok", sd.st_mode & 07777, st.st_mode & 07777);
  return 0;
}
