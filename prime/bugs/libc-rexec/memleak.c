/* rexec() never frees the login and the password that it got from ~/.netrc. */
#include "rexecd.h"
#include <malloc.h>
int main (void)
{
  char got[3000];
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  netrc ("machine 127.0.0.1 login me password 12345678901234567890123456789012345678901234567890\n");
  call ("127.0.0.1", NULL, NULL, got, sizeof got);
  size_t before = mallinfo ().uordblks;
  for (int i = 0; i < 100; i++)
    call ("127.0.0.1", NULL, NULL, got, sizeof got);
  size_t after = mallinfo ().uordblks;
  printf ("%s: 100 calls of rexec() leave %zd bytes allocated; expected: 0\n",
	  after > before + 1000 ? "BUG" : "ok", after - before);
  clean_up ();
  return 0;
}
