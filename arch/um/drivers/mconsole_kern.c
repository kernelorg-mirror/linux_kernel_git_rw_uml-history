/*
 * Copyright (C) 2001 Lennert Buytenhek (buytenh@gnu.org)
 * Licensed under the GPL
 */

#include "linux/kernel.h"
#include "linux/malloc.h"
#include "linux/init.h"
#include "linux/notifier.h"
#include "linux/reboot.h"
#include "linux/utsname.h"
#include "asm/irq.h"
#include "user_util.h"
#include "kern.h"
#include "mconsole.h"

extern int create_listening_socket(void);
extern int get_request(int fd, struct mconsole_request *req);
extern void handle_request(struct mconsole_request *req);

static int do_unlink_socket(struct notifier_block *, unsigned long, void *);

static struct notifier_block reboot_notifier = {
	notifier_call:		do_unlink_socket,
	priority:		0,
};

int do_unlink_socket(struct notifier_block *notifier, unsigned long what, 
		     void *data)
{
	return(unlink_socket());
}

void mconsole_get_ping_string(char *buf, int len)
{
	sprintf(buf, "OK uid=%i", getuid());
}

void mconsole_interrupt(int irq, void *dev_id, struct pt_regs *regs)
{
	int fd;
	struct mconsole_request req;

	fd = (int) dev_id;
	while (get_request(fd, &req)) {
		handle_request(&req);
	}

	reactivate_fd(fd);
}

void mconsole_halt(void)
{
	static struct tq_struct halt = {
		routine:	(void (*)(void *))machine_halt,
	};

	schedule_task(&halt);
}

void mconsole_reboot(void)
{
	static struct tq_struct reboot = {
		routine:	(void (*)(void *))machine_restart,
	};

	schedule_task(&reboot);
}

int mconsole_init(void)
{
	int err;
	int sock;

	sock = create_listening_socket();
	if (sock < 0) {
		printk("Failed to initialize management console\n");
		return 1;
	}

	register_reboot_notifier(&reboot_notifier);

	err = um_request_irq(MCONSOLE_IRQ, sock, mconsole_interrupt,
			     SA_INTERRUPT | SA_SHIRQ, "mconsole",
			     (void *)sock);
	if (err) {
		printk("Failed to get IRQ for management console\n");
		return 1;
	}
	
	printk("mconsole initialized on %s\n", socket_name);
	return 0;
}

__initcall(mconsole_init);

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
