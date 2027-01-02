/* A program in a directory whose name has an apostrophe loses its arguments. */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  check ("C:\\OBrien\\p a b", "[/cygdrive/c/OBrien/p][a][b]");
  check ("C:\\O'Brien\\p a b", "[/cygdrive/c/O'Brien/p][a][b]");
}
