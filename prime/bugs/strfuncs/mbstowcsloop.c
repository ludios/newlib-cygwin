/* The first 3 bytes of a 4 byte UTF-8 sequence, followed by a byte that can't
   continue or start one: _sys_mbstowcs() goes back forever.  If the buffer is
   limited, it reads memory behind the string and returns garbage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <syslog.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define NAME "a\xF0\x9F\x98\xFF" "b"
static void hex (const char *s) { for (; *s; s++) printf (*s > 32 && *s < 127 ? "%c" : "\\x%02x", (unsigned char) *s); }
int main (void)
{
  int bad = 0, ok, st;
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  char dir[] = "/tmp/mbloopXXXXXX"; mkdtemp (dir); chdir (dir);
  close (open (NAME, O_CREAT | O_RDWR, 0666));
  struct stat s; ok = !stat (NAME, &s); bad |= !ok;
  printf ("%s: stat() of a file just created: %s, expected: success\n", ok ? "ok" : "BUG", ok ? "success" : strerror (errno));
  DIR *d = opendir ("."); struct dirent *e;
  while ((e = readdir (d)))
    if (e->d_name[0] != '.')
      {
	ok = !strcmp (e->d_name, NAME); bad |= !ok;
	printf ("%s: created ", ok ? "ok" : "BUG"); hex (NAME); printf (", readdir() returned "); hex (e->d_name); puts ("");
	unlink (e->d_name);
      }
  closedir (d); chdir ("/"); rmdir (dir);
  pid_t p = fork ();
  if (!p) { openlog (NAME, 0, LOG_USER); _exit (0); }
  for (int i = 0; i < 50 && !(ok = waitpid (p, &st, WNOHANG) == p); i++) usleep (100000);
  bad |= !ok; printf ("%s: openlog() %s within 5 s\n", ok ? "ok" : "BUG", ok ? "returned" : "didn't return");
  if (!ok)
    {
      kill (p, SIGKILL);
      for (int i = 0; i < 50 && !(ok = waitpid (p, &st, WNOHANG) == p); i++) usleep (100000);
      printf ("%s: SIGKILL %s the process\n", ok ? "ok" : "BUG", ok ? "ended" : "didn't end");
    }
  return bad;
}
