#include "linux/unistd.h"
#include "linux/stddef.h"
#include "linux/spinlock.h"
#include "linux/sched.h"
#include "asm/current.h"
#include "kern_util.h"

extern rwlock_t xtime_lock;

extern struct timeval xtime;

int ntimers = 0;
int blocked_timers = 0;

void timer_handler(int signal)
{
  int is_user;

  ntimers++;
  block_signals(current);
  is_user = set_user_thread(NULL, 0);
  do_timer(NULL);
  do_bh();
  write_lock(&xtime_lock);
  gettimeofday(&xtime, NULL);
  write_unlock(&xtime_lock);
  unblock_signals(current);
  if(is_user && current->need_resched) schedule();
  block_signals(current);
  set_user_thread(NULL, is_user);
  unblock_signals(current);
}

void block_signals(void *t)
{
  struct task_struct *task;

  if(t == NULL) task = current;
  else task = t;
  task->thread.block_sigs = 1;
}

void unblock_signals(void *t)
{
  struct task_struct *task;

  if(t == NULL) task = current;
  else task = t;
  task->thread.block_sigs = 0;
}

int sigs_blocked(void *task)
{
  return(((struct task_struct *) task)->thread.block_sigs);
}

int set_signals(void *t, int block)
{
  struct task_struct *task;
  int ret;

  task = t;
  ret = task->thread.block_sigs;
  task->thread.block_sigs = block;
  return(ret);
}
