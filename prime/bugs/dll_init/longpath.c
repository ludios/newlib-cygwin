/* fork() always fails in a program whose Windows path is longer than 260
   characters, e.g. in a deep build directory. */
#include "dlltest.h"

static int fails (void)
{
  pid_t pid = fork ();
  if (pid == 0) _exit (0);
  return pid < 0 ? errno : 0;
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1) return fails ();
  char path[1000];
  for (int length = 150; length <= 300; length += 150)
    {
      strcpy (path, "/test/long");
      while (mkdir (path, 0755), strlen (path) < length) strcat (path, "/directory-with-a-long-name");
      strcat (path, "/program.exe");
      copy ("/proc/self/exe", path);
      pid_t pid = fork ();
      if (pid == 0) { execl (path, path, "fork", NULL); _exit (100); }
      int status;
      waitpid (pid, &status, 0);
      printf ("%s: fork() in a program with a path of %zu characters: %s, expected success\n", status ? "BUG" : "ok", strlen (path), status ? strerror (WEXITSTATUS (status)) : "success");
    }
}
