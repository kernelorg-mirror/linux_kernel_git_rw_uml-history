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
#include "linux/ctype.h"
#include "asm/irq.h"
#include "user_util.h"
#include "kern_util.h"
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

void mconsole_version(struct mconsole_request *req)
{
	char version[256];

	sprintf(version, "OK %s %s %s %s %s", system_utsname.sysname, 
		system_utsname.nodename, system_utsname.release, 
		system_utsname.version, system_utsname.machine);
	mconsole_reply(req, version);
}

void mconsole_halt(struct mconsole_request *req)
{
	static struct tq_struct halt = {
		routine:	(void (*)(void *))machine_halt,
	};

	mconsole_reply(req, "OK");
	schedule_task(&halt);
}

void mconsole_reboot(struct mconsole_request *req)
{
	static struct tq_struct reboot = {
		routine:	(void (*)(void *))machine_restart,
	};

	mconsole_reply(req, "OK");
	schedule_task(&reboot);
}

static struct config_command configs[] = {
	{ "gdb=", config_gdb },
};

void mconsole_config(struct mconsole_request *req)
{
	struct config_command *c;
	char *ptr = req->buf, *ok;
	int i, err;

	ptr += strlen("config");
	while(isspace(*ptr)) ptr++;
	for(i=0;i<sizeof(configs)/sizeof(configs[0]);i++){
		c = &configs[i];
		if(!strncmp(ptr, c->command, strlen(c->command))){
			err = c->handler(&ptr[strlen(c->command)]);
			if(err) ok = "ERR";
			else ok = "OK";
			mconsole_reply(req, ok);
			return;
		}
	}
	mconsole_reply(req, "ERR Bad configuration option");	
}

static struct remove_command removes[] = {
	{ "gdb", remove_gdb },
};

void mconsole_remove(struct mconsole_request *req)
{
	struct remove_command *r;
	char *ptr = req->buf, *ok;
	int i, err;

	ptr += strlen("remove");
	while(isspace(*ptr)) ptr++;
	for(i=0;i<sizeof(removes)/sizeof(removes[0]);i++){
		r = &removes[i];
		if(!strncmp(ptr, r->command, strlen(r->command))){
			err = r->handler();
			if(err) ok = "ERR";
			else ok = "OK";
			mconsole_reply(req, ok);
			return;
		}
	}
	mconsole_reply(req, "ERR Bad remove option");	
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
