#include "linux/sched.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

static void kill_off_processes(void)
{
  struct task_struct *p;
  int me;

  kill_aux_pids();
  me = getpid();
  for_each_task(p){
    if(p->thread.extern_pid != me) kill_pid(p->thread.extern_pid);
  }
  kill_pid(init_task.thread.extern_pid);
}

void machine_restart(char * __unused)
{
  kill_off_processes();
  input_op(INPUT_REBOOT);
  kill_pid(getpid());
}

void machine_power_off(void)
{
  kill_off_processes();
  input_op(INPUT_HALT);
  kill_pid(getpid());
}

void machine_halt(void)
{
  machine_power_off();
}
