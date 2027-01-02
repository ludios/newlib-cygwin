/* A relative path with parentheses loses its backslashes. */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  check ("p Downloads\\setup.exe", "[p][Downloads\\setup.exe]");
  check ("p Downloads\\setup(1).exe", "[p][Downloads\\setup(1).exe]");
}
