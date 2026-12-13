# xv6 (RISC-V): system calls, user-level alarms and two schedulers

Extensions to MIT's [xv6-riscv](https://github.com/mit-pdos/xv6-riscv) teaching kernel, written for the
Operating Systems and Networks course at IIIT Hyderabad. Everything runs under QEMU, and a CI job
boots each kernel build and checks it ([tests](#tests)).

| Feature | What it adds | Where |
|---|---|---|
| `getsyscount` + `syscount` | Counts how often a process and its descendants call one system call | `kernel/syscall.c`, `kernel/proc.c` (`exit`), `kernel/sysproc.c`, `user/syscount.c` |
| `sigalarm` / `sigreturn` | Calls a user function every *n* ticks of CPU time, then resumes where the process was | `kernel/trap.c` (`usertrap`), `kernel/sysproc.c`, `user/alarmtest.c` |
| Lottery scheduler (LBS) | Picks the next process by drawing a ticket; `settickets(n)` sets a process's share | `kernel/proc.c` (`scheduler`), `make SCHEDULER=LBS` |
| MLFQ scheduler | Four priority queues (1, 4, 8, 16-tick slices), demotion on using a full slice, a boost to the top queue every 48 ticks | `kernel/proc.c`, `kernel/trap.c`, `make SCHEDULER=MLFQ` |
| `waitx` | `wait` that also returns a child's run time and wait time, used to compare schedulers | `kernel/proc.c`, `user/schedulertest.c` |

## Build and run

```bash
sudo apt-get install gcc-riscv64-linux-gnu qemu-system-misc   # Ubuntu/Debian
cd initial-xv6/src
make qemu                      # round robin (the xv6 default)
make clean; make qemu SCHEDULER=LBS
make clean; make qemu SCHEDULER=MLFQ CPUS=1
```

Inside xv6: `syscount 32768 grep hello README` (32768 = 1 << 15, the number of `open`),
`alarmtest`, `schedulertest`, `lbstest`, `usertests -q`. Quit QEMU with Ctrl-a x.

## Tests

`tests/xv6.exp` boots a built kernel in QEMU, types commands into the xv6 shell and checks their
output. CI ([.github/workflows/ci.yml](.github/workflows/ci.yml)) builds the kernel three times
(round robin, LBS, MLFQ) and runs on each:

- `alarmtest`: the handler is called periodically, `sigreturn` restores every register, and the
  handler is not re-entered while it runs;
- `syscount 32768 syscounttest`: a process opens a file once, and each of its 3 children opens it
  twice and has a grandchild that opens it once. Exactly one line must be printed, by the `syscount`
  process, with the total of 10;
- `syscount` over `grep` (1 `open`) and over `forktest` (`fork` count);
- `schedulertest` on 1 CPU (prints average run and wait time);
- with LBS, `lbstest` on 1 CPU: two equal CPU-bound children with 1 and 9 tickets; the 9-ticket child must finish first;
- with round robin, the full xv6 `usertests` suite.

## Results

Measured under QEMU on one CPU (`make qemu SCHEDULER=... CPUS=1`), three runs each, times in
ticks. QEMU's speed depends on the host, so compare schedulers within this table only.

`schedulertest`: 10 children, 5 sleeping (I/O-bound) and 5 busy-looping (CPU-bound); average per child.

| Scheduler | Average run time | Average wait time (3 runs) |
|---|---|---|
| Round robin | 10-11 | 142, 143, 144 |
| Lottery | 10-11 | 127, 152, 153 |
| MLFQ | 10-11 | 133, 134, 134 |

`lbstest`: two children doing the same CPU-bound work, with 1 and 9 tickets (`settickets` only
matters under LBS). Wait time per child, three runs:

| Scheduler | 9-ticket child | 1-ticket child |
|---|---|---|
| Round robin | 65-71 | 65-70 |
| Lottery | 4-8 | 65-66 |
| MLFQ | 72-74 | 37 |

Round robin alternates the two children, so each waits about as long as the other runs. The lottery
gives the 9-ticket child about 90% of the draws: it waits only 4-8 ticks and finishes first in every
run, while the 1-ticket child waits for nearly all of its rival's run time. MLFQ ignores tickets; the
child that was forked first reaches the lower queues first, which explains the uneven but stable
split.

## How each feature works

### syscount

`getsyscount(mask)` records the system call to count (the set bit of `mask`) in the calling process
and marks it as the one that reports. `syscall()` increments the process's counter when the
dispatched call matches. Children inherit the mask with a zero count; when any process exits, it
adds its count, which already includes its own exited descendants, to its parent's (atomically,
under `wait_lock`, since the parent may be counting on another CPU). When the reporting process
exits, it prints `PID <pid> called <name> <n> times.` once. `user/syscount.c` calls
`getsyscount` and then `exec`s the command, so the count covers the command and everything it forks.

### sigalarm and sigreturn

`sigalarm(n, fn)` stores the interval and handler in the process. On each timer interrupt taken
from user mode, `usertrap` charges a tick; after `n` ticks, if the handler is not already running,
it saves a copy of the trapframe and sets the user program counter to `fn`. The handler ends with
`sigreturn()`, which restores the saved trapframe (all registers, including `a0`) and allows the
next alarm. `sigalarm(0, 0)` turns alarms off.

### Lottery-based scheduling (LBS)

Every process starts with 1 ticket, and a child inherits its parent's. On each scheduling decision
the scheduler sums the tickets of the runnable processes, draws a number in that range and walks the
runnable processes until the cumulative count passes it. If several runnable processes hold the
same number of tickets as the winner, the one that arrived first runs, so equal-ticket processes are
served first come, first served.

Trade-offs: a process holding many tickets takes most of the CPU, and a 1-ticket process among
heavy holders can wait a long time (no starvation guarantee, only a probabilistic share). The
arrival-time tie-break makes equal-ticket processes behave like FCFS rather than sharing fairly.

### MLFQ

New processes enter queue 0. The scheduler always runs a process from the lowest-numbered non-empty
queue. Queues 0-2 have slices of 1, 4 and 8 ticks: a process that has used its queue's slice of CPU
time moves down one queue, while one that blocks for I/O first stays where it is. Queue 3 (16 ticks)
is served round robin. Every 48 ticks all processes go back to queue 0, so CPU-bound processes that
sank to queue 3 are not starved.

![MLFQ queue levels over time](https://github.com/user-attachments/assets/2c749d69-e2b9-4ba7-9fc8-4bd56741fa20)

## Fixes made while adding the tests

- `syscount` printed a line from every process that inherited the mask (7 lines for
  `syscounttest`) and lost the counts of children that had already been reaped (the report said 1
  instead of 10). Counts now flow up to the parent on exit and only the `syscount` process prints.
- With newer binutils (2.40+), the user linker script let `.eh_frame` end up between the read-only
  sections and the page-aligned data, so every user program had one RWX segment and `exec` mapped its
  text writable; `usertests`' `textwrite` failed. `.eh_frame` is now placed with the read-only data.
- Build outputs (object files, binaries, `fs.img`) are no longer tracked; `make` regenerates them.

## License

xv6 is MIT-licensed by Frans Kaashoek, Robert Morris and Russ Cox ([LICENSE](initial-xv6/src/LICENSE)).
