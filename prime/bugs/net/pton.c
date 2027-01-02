/* inet_pton () accepts invalid addresses, and turns some of them into wrong ones. */
#include <stdio.h>
#include <string.h>
#include <arpa/inet.h>
int main ()
{
  const char *bad[] = {"1:2:3:4::5:6:7:8", "1:2:3:4:5:6::1.2.3.4", "::1:", "1:2:3:4:5:6:7:8:", "::0000000001", "192.168.010.001", "0000000001.2.3.4"};
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 7; i++)
    {
      unsigned char a[16]; char b[50] = "";
      int af = strchr (bad[i], ':') ? AF_INET6 : AF_INET, r = inet_pton (af, bad[i], a);
      if (r == 1)
	inet_ntop (af, a, b, sizeof b);
      printf ("%s: inet_pton (\"%s\") = %d %s, expected 0\n", r ? "BUG" : "ok", bad[i], r, b);
    }
  return 0;
}
