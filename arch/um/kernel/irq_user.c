/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/time.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"

struct irq_fd {
	struct irq_fd *next;
	void *id;
	int fd;
	int irq;
	int pid;
	int active;
};

static struct irq_fd *active_fds = NULL;
static fd_set active_fd_mask;
static int max_fd = -1;
static fd_set fds;
static fd_set save_fds;

void sigio_handler(int sig)
{
	struct sigcontext_struct *sc;
	struct irq_fd *irq_fd, *next;
	struct timeval tv;
	int i, n, user_mode, save_errno, count;

	sc = (struct sigcontext_struct *) (&sig + 1);
	user_mode = user_context(sc->esp_at_signal);
	save_errno = errno;
	change_sig(SIGUSR1, 1);
	if(user_mode) fill_in_regs(process_state(NULL, NULL, NULL), sc);
	fds = active_fd_mask;
	while(1){
		tv.tv_sec = 0;
		tv.tv_usec = 0;
		if((n = select(max_fd + 1, &fds, NULL, NULL, &tv)) < 0){
			printk("sigio_handler : select returned %d, "
			       "errno = %d\n", n, errno);
			break;
		}
		save_fds = fds;
		count = 0;
		for(i=0;i<=max_fd;i++){
			if(FD_ISSET(i, &fds)){
				FD_CLR(i, &active_fd_mask);
				count++;
			}
		}
		if(count == 0) break;
		for(irq_fd=active_fds;irq_fd != NULL;irq_fd = irq_fd->next){
			if(FD_ISSET(irq_fd->fd, &fds)) irq_fd->active = 1;
		}
		fds = save_fds;
		for(irq_fd=active_fds;irq_fd != NULL;irq_fd = next){
			/* This mysterious assignment protects us against
			 * the irq handler freeing the irq from under us.
			 */
			next = irq_fd->next;
			if(irq_fd->active){
				irq_fd->active = 0;
				do_IRQ(irq_fd->irq, user_mode);
			}
		}
	}
	if(user_mode){
		interrupt_end();
		block_signals();
	}
	change_sig(SIGUSR1, 0);
	set_user_thread(NULL, user_mode, 0, 0);
	errno = save_errno;
}

int activate_fd(int irq, int fd, void *dev_id)
{
	struct irq_fd *new_fd;
	int pid, retval;

	for(new_fd = active_fds;new_fd;new_fd = new_fd->next){
		if(new_fd->fd == fd){
			printk("Registering fd %d twice\n", fd);
			printk("Irqs : %d, %d\n", new_fd->irq, irq);
			printk("Ids : 0x%x, 0x%x\n", new_fd->id, dev_id);
			return(-EIO);
		}
	}
	if((retval = fcntl(fd, F_SETFL, O_ASYNC | O_NONBLOCK)) < 0){
		printk("Failed to set O_ASYNC and O_NONBLOCK on fd # %d, "
		       "errno = %d\n", fd, errno);
		return(-retval);
	}
	pid = external_pid(NULL);
	if((retval = fcntl(fd, F_SETOWN, pid)) < 0){
		printk("Failed to fcntl F_SETOWN fd %d to pid %d, "
		       "errno = %d\n", pid, errno);
		return(-retval);
	}
	new_fd = um_kmalloc(sizeof(*new_fd));
	if(new_fd == NULL) return(-ENOMEM);
	new_fd->next = active_fds;
	new_fd->id = dev_id;
	new_fd->irq = irq;
	new_fd->fd = fd;
	new_fd->pid = current_external_pid();
	new_fd->active = 0;
	active_fds = new_fd;
	if(fd > max_fd) max_fd = fd;
	FD_SET(fd, &active_fd_mask);
	return(0);
}

void free_irq_fd(void *dev_id)
{
	struct irq_fd **prev;

	prev = &active_fds;
	while(*prev != NULL){
		if((*prev)->id == dev_id){
			struct irq_fd *old_fd = *prev;
			*prev = (*prev)->next;
			FD_CLR(old_fd->fd, &active_fd_mask);
			kfree(old_fd);
			return;
		}
		prev = &(*prev)->next;
	}
}

void reactivate_fd(int fd)
{
	FD_SET(fd, &active_fd_mask);
}

void forward_interrupts(int pid)
{
	struct irq_fd *irq;

	for(irq=active_fds;irq != NULL;irq = irq->next){
		if(fcntl(irq->fd, F_SETOWN, pid) < 0){
			int save_errno = errno;
			if(fcntl(irq->fd, F_GETOWN, 0) != pid){
				printk("Failed to forward %d to pid %d, "
				       "errno = %d\n", irq->fd, pid, 
				       save_errno);
			}
		}
		irq->pid = pid;
	}
}

void init_irq_signals(int on_sigstack)
{
	int flags;

	flags = on_sigstack ? SA_ONSTACK : 0;
	set_handler(SIGVTALRM, timer_handler, flags, SIGUSR1, SIGVTALRM, 
		    SIGALRM, SIGIO, SIGUSR2, -1);
	set_handler(SIGIO, sigio_handler, flags, SIGUSR1, SIGVTALRM, SIGIO,
		    SIGALRM, SIGUSR2, -1);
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
