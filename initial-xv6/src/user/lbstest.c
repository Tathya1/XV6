// Lottery scheduling check (build with SCHEDULER=LBS, run with CPUS=1): two CPU-bound children do
// the same amount of work, one with 1 ticket and one with 9. The 9-ticket child should win about
// 90% of the draws and so finish first; with ~100 ticks of work each, the 1-ticket child finishing
// first is vanishingly unlikely. Prints both children's run and wait times (ticks, from waitx).
#include "kernel/types.h"
#include "user/user.h"

#define ROUNDS 10
#define WORK 300000000  // per round; ~10 ticks under QEMU

static int spawn(int tickets)
{
  int pid = fork();
  if (pid < 0)
  {
    fprintf(2, "lbstest: fork failed\n");
    exit(1);
  }
  if (pid == 0)
  {
    settickets(tickets);
    for (int r = 0; r < ROUNDS; r++)
      for (volatile int i = 0; i < WORK; i++)
        ;
    exit(0);
  }
  return pid;
}

int main(void)
{
  int low = spawn(1);
  int high = spawn(9);
  int first = 0;
  for (int n = 0; n < 2; n++)
  {
    int wtime, rtime;
    int pid = waitx(0, &wtime, &rtime);
    if (n == 0)
      first = pid;
    printf("lbstest: %s-ticket child: rtime %d, wtime %d\n", pid == high ? "9" : "1", rtime, wtime);
  }
  printf("lbstest: the %s-ticket child finished first\n", first == high ? "9" : (first == low ? "1" : "?"));
  exit(0);
}
