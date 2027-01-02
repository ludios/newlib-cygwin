/* sigaltstack (&new, &old) must return the previous stack in old. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  stack_t a = { .ss_sp = malloc (65536), .ss_size = 65536 };
  stack_t b = { .ss_sp = malloc (65536), .ss_size = 65536 };
  stack_t old = { 0 };
  sigaltstack (&a, NULL);
  int r = sigaltstack (&b, &old);
  printf ("%s: sigaltstack (&b, &old) = %d, old is %s, expected a\n", old.ss_sp == a.ss_sp ? "ok" : "BUG",
	  r, old.ss_sp == a.ss_sp ? "a" : old.ss_sp == b.ss_sp ? "b (the new one)" : "something else");
  return 0;
}
