/* An argument with a { that has no } gets cut there. */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  check ("p s/}/x/ f", "[p][s/}/x/][f]");
  check ("p s/{/x/ f", "[p][s/{/x/][f]");
}
