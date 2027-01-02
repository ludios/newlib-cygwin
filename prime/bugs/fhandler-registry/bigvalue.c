/* open() of a registry value of more than 1.5 MB aborts the program. */
#include "reg.h"
int main (int argc, char **argv)
{
  size_t size = argc > 1 ? atol (argv[1]) : 1600000;
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"bigvalue");
  set_value (k, L"big", REG_BINARY, calloc (size, 1), size); RegCloseKey (k);
  pid_t pid = fork ();
  if (!pid)
    {
      int fd = open (BASE "/bigvalue/big", O_RDONLY);
      static char b[65536]; ssize_t n; size_t sum = 0;
      while ((n = read (fd, b, sizeof b)) > 0) sum += n;
      _exit (fd < 0 ? 1 : sum != size ? 2 : 0);
    }
  int st; waitpid (pid, &st, 0); drop_key (L"bigvalue");
  printf ("%s: reading a value of %zu bytes: the program ended with status 0x%x%s, expected 0\n", st ? "BUG" : "ok", size, st, WIFSIGNALED (st) ? " (signal)" : "");
  return 0;
}
