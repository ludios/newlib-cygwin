/* More than ten arguments that begin with @, although no such files exist */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  check ("p @1 @2 @3 @4 @5 @6 @7 @8 @9 @10",
	 "[p][@1][@2][@3][@4][@5][@6][@7][@8][@9][@10]");
  check ("p @1 @2 @3 @4 @5 @6 @7 @8 @9 @10 @11",
	 "[p][@1][@2][@3][@4][@5][@6][@7][@8][@9][@10][@11]");
  /* api_fatal() has a buffer of 4096 bytes for its message. */
  static char line[10000] = "p @1 @2 @3 @4 @5 @6 @7 @8 @9 @10 @";
  memset (line + strlen (line), 'x', 9000);
  DWORD code = launch (line);
  printf ("with an 11th argument of 9000 bytes: exit code 0x%lx%s, %zu bytes of output\n", code,
	  code == HUNG ? " (hung)" : "", strlen (out));
}
