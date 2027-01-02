/* Quotes that are escaped with a backslash, as Windows programs do it. */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  /* Python's subprocess.run ([PROGRAM, '-d', '{"a":1}', 'url']), and the same
     with Go and Rust, as there is no space in the argument */
  check ("p -d {\\\"a\\\":1} url", "[p][-d][{\"a\":1}][url]");
  check ("p a\\\"b c", "[p][a\"b][c]");
  /* Python quotes an argument only if it has a space or a tab. */
  check ("p a\nb c", "[p][a\nb][c]");
  SetEnvironmentVariableA ("CYGWIN", "noglob");
  printf ("With CYGWIN=noglob:\n");
  check ("p \"say \\\"hello\\\" now\" c", "[p][say \"hello\" now][c]");
  check ("p \"a \\\"b c\\\" d\" e", "[p][a \"b c\" d][e]");
}
