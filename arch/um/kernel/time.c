/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <unistd.h>

/* This mess is because timeradd and timersub are protected by __USE_GNU
 * on Debian systems
 */
#ifndef __USE_GNU
#define __REM_GNU
#define __USE_GNU
#include <sys/time.h>
#endif
#ifdef __REM_GNU
#undef __USE_GNU
#undef __REM_GNU
#endif

#include <sys/time.h>
#include <signal.h>
#include <errno.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"

void timer_handler(int sig)
{
	struct sigcontext_struct *sc;
	int user_mode, save_errno;

	save_errno = errno;
	sc = (struct sigcontext_struct *) (&sig + 1);
	user_mode = user_context(sc->esp_at_signal);
	change_sig(SIGUSR1, 1);
	unblock_signals();
	timer_irq(user_mode, sc);
	if(user_mode){
		interrupt_end();
		block_signals();
	}
	change_sig(SIGUSR1, 0);
	set_user_thread(NULL, user_mode, 0, 0);
	errno = save_errno;
}

static struct itimerval profile_interval;

void get_profile_timer(void)
{
	getitimer(ITIMER_PROF, &profile_interval);
}

static void set_interval(int timer_type)
{
	struct itimerval interval;

	interval.it_interval.tv_sec = 0;
	interval.it_interval.tv_usec = 1000000/hz();
	interval.it_value.tv_sec = 0;
	interval.it_value.tv_usec = 1000000/hz();
	if(setitimer(timer_type, &interval, NULL) == -1)
		panic("setitimer failed - errno = %d\n", errno);
}

void idle_timer(void)
{
	if(signal(SIGVTALRM, SIG_IGN) == SIG_ERR)
		panic("Couldn't unset SIGVTALRM handler");
	if(signal(SIGALRM, timer_handler) == SIG_ERR)
		panic("Couldn't set SIGALRM handler");
	set_interval(ITIMER_REAL);
}

void time_init(void)
{
	if(signal(SIGVTALRM, boot_timer_handler) == SIG_ERR)
		panic("Couldn't set SIGVTALRM handler");
	set_interval(ITIMER_VIRTUAL);
}

void set_timers(int set_signal)
{
	__sighandler_t handler;
	struct sigaction action;

	if(set_signal){
		if(signal(SIGVTALRM, timer_handler) == SIG_ERR)
			panic("Couldn't set SIGVTALRM handler");
		set_interval(ITIMER_VIRTUAL);
	}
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

struct timeval local_offset = { 0, 0 };

void do_gettimeofday(struct timeval *tv)
{
	gettimeofday(tv, NULL);
	timeradd(tv, &local_offset, tv);
}

void do_settimeofday(struct timeval *tv)
{
	struct timeval now;

	gettimeofday(&now, NULL);
	timersub(tv, &now, &local_offset);
}

void idle_sleep(int secs)
{
	struct timespec ts;

	ts.tv_sec = secs;
	ts.tv_nsec = 0;
	nanosleep(&ts, &ts);
}

/*
 * Overrides for Emacs so that we follow Linus's tabbing style.
 * Emacs will notice this stuff at the end of the file and automatically
 * adjust the settings for this buffer only.  This must remain at the end
 * of the file.
 * ---------------------------------------------------------------------------
 * Local variables:
 * c-file-style: "linux"
 * End:
 */
