#include "linux/unistd.h"
#include "linux/stddef.h"
#include "linux/spinlock.h"
#include "linux/sched.h"
#include "asm/current.h"
#include "kern_util.h"

extern rwlock_t xtime_lock;

extern struct timeval xtime;

int pid_counts[100];

void timer_handler(int signal)
{
  int pid, is_user;

  block_signals();
  write_lock(&xtime_lock);
  is_user = set_user_thread(0);
  pid = current_pid();
  if(pid < 100) pid_counts[pid]++;
  do_timer(NULL);
  do_bh();
  gettimeofday(&xtime, NULL);
  write_unlock(&xtime_lock);
  unblock_signals();
  if(is_user && current->need_resched) schedule();
  block_signals();
  set_user_thread(is_user);
  unblock_signals();
}
