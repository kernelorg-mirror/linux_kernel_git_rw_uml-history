#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <sched.h>
#include <sys/wait.h>
#include <sys/ptrace.h>
#include <asm/ptrace.h>
#include <signal.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"

void finish_exec(int pid, unsigned long ip, unsigned long sp)
{
  if((ptrace(PTRACE_POKEUSER, pid, UM_SP_OFFSET, sp) < 0) ||
     (ptrace(PTRACE_POKEUSER, pid, UM_IP_OFFSET, ip) < 0) ||
     (ptrace(PTRACE_POKEUSER, pid, UM_ELF_ZERO_OFFSET, 0) < 0) ||
     (ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0))
    panic("Couldn't start execed proc");
}
