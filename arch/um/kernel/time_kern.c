/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/unistd.h"
#include "linux/stddef.h"
#include "linux/spinlock.h"
#include "linux/sched.h"
#include "linux/interrupt.h"
#include "linux/init.h"
#include "linux/delay.h"
#include "asm/param.h"
#include "asm/current.h"
#include "kern_util.h"
#include "user_util.h"

extern rwlock_t xtime_lock;

extern struct timeval xtime;

int hz(void)
{
	return(HZ);
}

int timer_irq_inited = 0;

void timer_irq(int user_mode)
{
	if(!timer_irq_inited) return;
	do_IRQ(TIMER_IRQ, user_mode);
}

void boot_timer_handler(int sig)
{
	struct pt_regs regs;

	regs.user_mode = 0;
	do_timer(&regs);
}

void timer(int irq, void *dev, struct pt_regs *regs)
{
	do_timer(regs);
	write_lock(&xtime_lock);
	gettimeofday(&xtime, NULL);
	write_unlock(&xtime_lock);
}

void __delay(unsigned long time)
{
	int i;

	for(i=0;i<loops_per_jiffy * HZ;i++) ;
}

extern void __udelay(unsigned long usecs)
{
	int i, n;

	n = (loops_per_jiffy * HZ) / 1000000;
	for(i=0;i<n;i++) ;
}

extern void __const_udelay(unsigned long usecs)
{
	int i, n;

	n = (loops_per_jiffy * HZ) / 1000000;
	for(i=0;i<n;i++) ;
}

int __init timer_init(void)
{
	int err;

	if((err = request_irq(TIMER_IRQ, timer, SA_INTERRUPT, "timer", 
			      NULL)) != 0)
		printk("timer_init : request_irq failed - errno = %d\n", -err);
	timer_irq_inited = 1;
	idle_timer();
	return(0);
}

__initcall(timer_init);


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
