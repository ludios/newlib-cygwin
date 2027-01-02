/* res_close() in a program that hasn't looked up anything: it must do nothing. */
#include "dns.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (fcntl (0, F_GETFD) < 0) open ("/dev/null", O_RDONLY);
  res_close ();
  if (fcntl (0, F_GETFD) < 0) printf ("BUG: res_close() closed stdin (descriptor 0); expected: it stays open\n");
  else printf ("ok: res_close() left stdin open\n");
}
