#include <stdio.h>
#include <unistd.h>
#include <sys/time.h>
#include <signal.h>
#include <errno.h>
#include "user_util.h"
#include "kern_util.h"
#include "proc_arch.h"
#include "user.h"

extern void timer_handler(int signal);

static struct itimerval profile_interval;

void get_profile_timer(void)
{
  getitimer(ITIMER_PROF, &profile_interval);
}

static void set_interval(void)
{
  struct itimerval interval;

  interval.it_interval.tv_sec = 0;
  interval.it_interval.tv_usec = 100000;
  interval.it_value.tv_sec = 0;
  interval.it_value.tv_usec = 100000;
  if(setitimer(ITIMER_VIRTUAL, &interval, NULL) == -1)
    panic("setitimer ITIMER_VIRTUAL failed - errno = %d\n", errno);
}

void time_init(void)
{
  if(signal(SIGVTALRM, timer_handler) == SIG_ERR)
    panic("Couldn't set SIGVTALRM handler");
  set_interval();
}

void set_timers(void)
{
  __sighandler_t handler;
  struct sigaction action;

  set_interval();
  handler = signal(SIGPROF, SIG_DFL);
  action.sa_handler = handler;
  sigemptyset(&action.sa_mask);
  action.sa_flags = SA_RESTART;
  action.sa_restorer = NULL;
  if(sigaction(SIGPROF, &action, NULL) < 0)
    panic("sigaction failed");
  if(setitimer(ITIMER_PROF, &profile_interval, NULL) == -1)
    panic("setitimer ITIMER_PROF failed - errno = %d\n", errno);
}

extern unsigned long loops_per_sec;

void __delay(unsigned long time)
{
  int i;

  for(i=0;i<loops_per_sec;i++) ;
}

extern void __udelay(unsigned long usecs)
{
  int i, n;

  n = loops_per_sec/1000000;
  for(i=0;i<n;i++) ;
}

extern void __const_udelay(unsigned long usecs)
{
  int i, n;

  n = loops_per_sec/1000000;
  for(i=0;i<n;i++) ;
}

void do_gettimeofday(struct timeval *tv)
{
  gettimeofday(tv, NULL);
}

void do_settimeofday(struct timeval *tv)
{
   UNDEFINED_BODY("do_settimeofday");
}

static int block_sigs = 0;

void block_signals(void)
{
  block_sigs = 1;
}

void unblock_signals(void)
{
  block_sigs = 0;
}

int sigs_blocked(void)
{
  return(block_sigs);
}

int set_signals(int block)
{
  int ret;

  ret = block_sigs;
  block_sigs = block;
  return(ret);
}
