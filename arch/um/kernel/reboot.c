#include "linux/sched.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

static int kill_off_processes(void)
{
  struct task_struct *p;
  int me, main_pid;

  main_pid = kill_aux_pids();
  me = getpid();
  for_each_task(p){
    if(p->thread.extern_pid != me) kill_pid(p->thread.extern_pid);
  }
  kill_pid(init_task.thread.extern_pid);
  return(main_pid);
}

extern struct task_struct *input_task;

void machine_restart(char * __unused)
{
  input_task = current;
  current->thread.request.u.input_request.op = INPUT_REBOOT;
  usr1_pid(kill_off_processes());
  kill_pid(getpid());
}

void machine_power_off(void)
{
  input_task = current;
  current->thread.request.u.input_request.op = INPUT_HALT;
  usr1_pid(kill_off_processes());
  kill_pid(getpid());
}

void machine_halt(void){
  KERN_UNTESTED();
}
