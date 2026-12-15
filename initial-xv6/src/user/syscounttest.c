// Exercise for syscount: run as `syscount 32768 syscounttest` (32768 = 1 << SYS_open).
// The process opens README once; each of 3 children opens it twice and has a grandchild that opens
// it once. Expected report, printed once by the syscount process: 1 + 3 * (2 + 1) = 10 opens.
#include "kernel/types.h"
#include "user/user.h"
#include "kernel/fcntl.h"

static void open_close(int times)
{
  for (int i = 0; i < times; i++)
  {
    int fd = open("README", O_RDONLY);
    if (fd < 0)
    {
      fprintf(2, "syscounttest: cannot open README\n");
      exit(1);
    }
    close(fd);
  }
}

int main(void)
{
  open_close(1);
  for (int c = 0; c < 3; c++)
  {
    int pid = fork();
    if (pid < 0)
    {
      fprintf(2, "syscounttest: fork failed\n");
      exit(1);
    }
    if (pid == 0)
    {
      open_close(2);
      int g = fork();
      if (g == 0)
      {
        open_close(1);
        exit(0);
      }
      wait(0);
      exit(0);
    }
  }
  for (int c = 0; c < 3; c++)
    wait(0);
  exit(0);
}
