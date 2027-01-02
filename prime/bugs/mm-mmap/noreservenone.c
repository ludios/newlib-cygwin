/* mprotect(PROT_NONE) throws away the contents of MAP_NORESERVE memory. */
#include "common.h"

int
main ()
{
  setup ();
  char *p = map (NULL, 4 * page, RW, NORES, -1, 0);
  strcpy (p, "data");
  if (mprotect (p, page, PROT_NONE) || mprotect (p, page, RW))
    perror ("mprotect");
  printf ("%s: after mprotect(PROT_NONE) and mprotect(PROT_READ|PROT_WRITE), "
	  "the memory contains \"%s\", expected \"data\"\n",
	  strcmp (p, "data") ? "BUG" : "ok", p);
}
