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
  if((ptrace(PTRACE_POKEUSER, pid, 4 * UESP, sp) < 0) ||
     (ptrace(PTRACE_POKEUSER, pid, 4 * EIP, ip) < 0) ||
     (ptrace(PTRACE_POKEUSER, pid, 4 * EDX, 0) < 0) ||
     (ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0))
    panic("Couldn't start execed proc");
}

void continue_execing_proc(int pid)
{
  if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
    panic("Couldn't continue execing proc");
  wait_for_stop(pid, SIGSTOP);
}
