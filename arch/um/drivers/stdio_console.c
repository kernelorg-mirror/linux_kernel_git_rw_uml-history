/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/posix_types.h"
#include "linux/tty.h"
#include "linux/tty_flip.h"
#include "linux/types.h"
#include "linux/major.h"
#include "linux/kdev_t.h"
#include "linux/console.h"
#include "linux/string.h"
#include "linux/sched.h"
#include "linux/list.h"
#include "linux/init.h"
#include "linux/interrupt.h"
#include "asm/current.h"
#include "asm/softirq.h"
#include "asm/hardirq.h"
#include "stdio_console.h"
#include "chan_kern.h"
#include "user_util.h"
#include "kern_util.h"
#include "init.h"

#define MAX_TTYS (8)

static struct tty_driver console_driver;
static struct tty_struct *console_table[MAX_TTYS];
static struct termios *console_termios[MAX_TTYS];
static struct termios *console_termios_locked[MAX_TTYS];
static int console_refcount;

void stdio_announce(char *dev_name, int dev)
{
	printk(KERN_INFO "Virtual console %d assigned device '%s'\n", dev,
	       dev_name);
}

static struct chan_opts opts = {
	announce: 	stdio_announce,
	xterm_title:	"Virtual Console #%d",
	raw:		1,
};

static struct chan_ops init_console_ops = {
	init : 		NULL,
	open : 		NULL,
	close :		NULL,
	read : 		NULL,
	write :		NULL,
	console_write :	generic_write,
	window_size :	NULL,
	free : 		NULL
};

static struct chan init_console_chan = {
	list : 		{ },
	primary :	1,
	input :		0,
	output :	1,
	opened :	1,
	fd :		1,
	pri :		INIT_STATIC,
	ops :		&init_console_ops,
	data :		NULL
};

static struct vt {
	char *init_str;
	int init_pri;
	struct list_head chan_list;
	int count;
	struct tty_struct *tty;
	struct semaphore sem;
} vts[MAX_TTYS] = { { init_str : 	"fd:0,fd:1",
		      init_pri :	INIT_STATIC,
		      chan_list : 	LIST_HEAD_INIT(vts[0].chan_list), 
		      count : 		0, 
		      tty : 		NULL,
		      sem :		{ } },
		    [ 1 ... MAX_TTYS - 1 ] = 
		    { init_str :	"xterm", 
		      init_pri :	INIT_STATIC,
		      chan_list : 	{ }, 
		      count : 		0, 
		      tty : 		NULL,
		      sem :		{ } } };

static void console_interrupt(int irq, void *dev, struct pt_regs *unused)
{
	struct vt *term = dev;

	if(term->count > 0) chan_interrupt(&term->chan_list, term->tty);
}

static int setup_console_irq(int fd, int input, int output, void *data)
{
	return(um_request_irq(CONSOLE_IRQ, fd, console_interrupt, 
			      SA_INTERRUPT | SA_SHIRQ, "console", data));
}

static int open_console_nocount(int line)
{
	int err;

	if(list_empty(&vts[line].chan_list)){
		err = parse_chan_pair(vts[line].init_str, 
				      &vts[line].chan_list, 
				      vts[line].init_pri, line, &opts);
		if(err) return(err);

		err = open_chan(&vts[line].chan_list);
		if(err) return(err);
	}

	enable_chan(&vts[line].chan_list, setup_console_irq, &vts[line]);
	return(0);
}

static int open_console(int line, struct tty_struct *tty)
{
	int err = 0;

	down(&vts[line].sem);
	if(vts[line].count == 0){
		err = open_console_nocount(line);
		if(err) goto out;
	}
	vts[line].count++;
	vts[line].tty = tty;
 out:
	up(&vts[line].sem);
	return(-err);
}

static int con_open(struct tty_struct * tty, struct file * filp)
{
	int line, ret;

	line = MINOR(tty->device) - tty->driver.minor_start;
	ret = open_console(line, tty);
	chan_window_size(&vts[line].chan_list, &tty->winsize.ws_row, 
			 &tty->winsize.ws_col);	
	return(ret);
}

static void close_console(int line)
{
	vts[line].count--;
	if(vts[line].count == 0){
		disable_chan(&vts[line].chan_list);
		vts[line].tty = NULL;
	}

}

static void con_close(struct tty_struct * tty, struct file * filp)
{
	close_console(MINOR(tty->device) - tty->driver.minor_start);
}

static int con_write(struct tty_struct * tty, int from_user, 
		     const unsigned char *buf, int count)
{
	int line;

	if(in_interrupt() && tty->stopped) return 0;
	while(tty->stopped) schedule();

	line = MINOR(tty->device) - tty->driver.minor_start;
	return(write_chan(&vts[line].chan_list, buf, count));
}

static int write_room(struct tty_struct *tty)
{
	return(1024);
}

static void set_termios(struct tty_struct *tty, struct termios * old)
{
}

static int chars_in_buffer(struct tty_struct *tty)
{
	return(0);
}

static void console_winch(void)
{
	int i;

	for(i=0;i<sizeof(vts)/sizeof(vts[0]);i++){
		if((vts[i].count > 0) &&
		   chan_window_size(&vts[i].chan_list, 
				    &vts[i].tty->winsize.ws_row, 
				    &vts[i].tty->winsize.ws_col))
			kill_pg(vts[i].tty->pgrp, SIGWINCH, 1);
	}
}

static struct winch_handler winch = { list : 	LIST_HEAD_INIT(winch.list),
				      proc :	console_winch };

extern void tty_register_devfs(struct tty_driver *driver, unsigned int flags,
			       unsigned int minor);
extern void tty_unregister_devfs (struct tty_driver *driver, unsigned minor);

int stdio_init(void)
{
	int i;

	printk(KERN_INFO "Initializing stdio console driver\n");
	memset(&console_driver, 0, sizeof(struct tty_driver));
	console_driver.magic = TTY_DRIVER_MAGIC;
	console_driver.driver_name = "stdio console";
	console_driver.name = "ttys/%d";
	console_driver.major = TTY_MAJOR;
	console_driver.minor_start = 0;
	console_driver.num = 8;
	console_driver.type = TTY_DRIVER_TYPE_CONSOLE;
	console_driver.subtype = SYSTEM_TYPE_CONSOLE;
	console_driver.init_termios = tty_std_termios;
	console_driver.flags = TTY_DRIVER_REAL_RAW | TTY_DRIVER_NO_DEVFS;
	console_driver.refcount = &console_refcount;
	console_driver.table = console_table;
	console_driver.termios = console_termios;
	console_driver.termios_locked = console_termios_locked;

	console_driver.open = con_open;
	console_driver.close = con_close;
	console_driver.write = con_write;
	console_driver.put_char = NULL;
	console_driver.flush_chars = NULL;
	console_driver.write_room = write_room;
	console_driver.chars_in_buffer = chars_in_buffer;
	console_driver.flush_buffer = NULL;
	console_driver.ioctl = NULL;
	console_driver.throttle = NULL;
	console_driver.unthrottle = NULL;
	console_driver.send_xchar = NULL;
	console_driver.set_termios = set_termios;
	console_driver.stop = NULL;
	console_driver.start = NULL;
	console_driver.hangup = NULL;
	console_driver.break_ctl = NULL;
	console_driver.wait_until_sent = NULL;
	console_driver.read_proc = NULL;
	if (tty_register_driver(&console_driver))
		panic("Couldn't register console driver\n");
	for(i=0;i<MAX_TTYS;i++){
		tty_register_devfs(&console_driver, 0, i);
	}

	for(i = 0; i < sizeof(vts)/sizeof(vts[0]); i++){
		INIT_LIST_HEAD(&vts[i].chan_list);
		sema_init(&vts[i].sem, 1);
	}
	
	/* Called without holding the semaphore, but there is nothing else
	 * running now.
	 */
	open_console(0, NULL);
	add_winch_handler(&winch);
	return(0);
}

__initcall(stdio_init);

static void console_write(struct console *console, const char *string, 
			  unsigned len)
{
	console_write_chan(&vts[console->index].chan_list, string, len);
}

static kdev_t console_device(struct console *c)
{
	return MKDEV(TTY_MAJOR, c->index);
}

static int console_setup(struct console *co, char *options)
{
	return(0);
}

static struct console stdiocons = {
	"tty",
	console_write,
	NULL,
	console_device,
	NULL,
	NULL,
	console_setup,
	CON_PRINTBUFFER,
	-1,
	0,
	NULL
};

void stdio_console_init(void)
{
	list_add(&init_console_chan.list, &vts[0].chan_list);
	register_console(&stdiocons);
}

static int console_chan_setup(char *str)
{
	int i, n;
	char *end;

	if(*str == '=') n = -1;
	else {
		n = simple_strtoul(str, &end, 0);
		if(*end != '='){
			printk(KERN_ERR 
			       "console_chan_setup failed to parse \"%s\"\n", 
			       str);
			return(1);
		}
		str = end;
	}
	str++;
	if(n == -1){
		for(i=0;i<sizeof(vts)/sizeof(vts[0]);i++){
			if(vts[i].init_pri <= INIT_ALL){
				vts[i].init_str = str;
				vts[i].init_pri = INIT_ALL;
			}
		}
	}
	else if(vts[n].init_pri <= INIT_ONE){
		vts[n].init_str = str;
		vts[n].init_pri = INIT_ONE;
	}
	return(1);
}

__setup("con", console_chan_setup);
__channel_help(console_chan_setup, "con");

static void console_exit(void)
{
	int i;

	close_console(0);
	for(i=0;i<sizeof(vts)/sizeof(vts[0]);i++){
		close_chan(&vts[i].chan_list);
	}
}

__uml_exitcall(console_exit);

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
