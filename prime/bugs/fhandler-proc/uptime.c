/* The 2nd number of /proc/uptime is the sum of the idle times of all CPUs, as in
   the first line of /proc/stat.  */
#include <stdio.h>
#include <unistd.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  double up, idle, user, nice, sys, idle2;
  fscanf (fopen ("/proc/uptime", "r"), "%lf %lf", &up, &idle);
  fscanf (fopen ("/proc/stat", "r"), "cpu %lf %lf %lf %lf", &user, &nice, &sys, &idle2);
  idle2 /= sysconf (_SC_CLK_TCK);
  long n = sysconf (_SC_NPROCESSORS_ONLN);
  printf ("%s: idle time of %ld CPUs in /proc/uptime: %.0f s, expected about %.0f s as in /proc/stat (uptime: %.0f s)\n",
	  idle > idle2 * .8 ? "ok" : "BUG", n, idle, idle2, up);
}
