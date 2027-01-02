/* A command line of only a space makes the program hang before main(). */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  DWORD code = launch (" ");
  if (code == HUNG)
    printf ("BUG: with a command line of one space, the program hung before main(), expected it to run\n");
  else
    printf ("%s: with a command line of one space, exit code 0x%lx, output %s\n", code ? "BUG" : "ok", code, out);
}
