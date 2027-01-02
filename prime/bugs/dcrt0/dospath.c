/* A DOS path with a wildcard, but without quotes, overflows a buffer on the
   stack by one byte for each backslash. What follows there is the command line
   that is being split, so it changes the earlier arguments. */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  check ("p a C:\\1\\2\\3\\4\\55\\*", "[p][a][C:\\1\\2\\3\\4\\55\\*]");
  check ("p -r C:\\xx\\1\\2\\3\\4\\5\\6\\7\\8\\9\\a\\b\\c\\d\\*.txt dest",
	 "[p][-r][C:\\xx\\1\\2\\3\\4\\5\\6\\7\\8\\9\\a\\b\\c\\d\\*.txt][dest]");
}
