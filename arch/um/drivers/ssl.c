/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/fs.h"
#include "linux/tty.h"
#include "linux/tty_driver.h"
#include "linux/major.h"
#include "linux/mm.h"
#include "linux/init.h"
#include "asm/termbits.h"
#include "ssl.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

static int ssl_version = 0;

static struct tty_driver ssl_driver;

static int ssl_refcount = 0;

#define NR_PORTS 64

static struct tty_struct *ssl_table[NR_PORTS];
static struct termios *ssl_termios[NR_PORTS];
static struct termios *ssl_termios_locked[NR_PORTS];

static struct {
	int master_fd;
	struct tty_struct *tty;
} private[NR_PORTS];

void ssl_receive_char(int fd, char ch)
{
	struct tty_struct *tty;
	int i;

	for(i=0;i<NR_PORTS;i++){
		if(private[i].master_fd == fd)
			break;
	}
	if(i == NR_PORTS)
		panic("ssl_receive_chars couldn't find fd %d\n", fd);
	tty = private[i].tty;
	if(tty == NULL) return;
	if (tty->flip.count >= TTY_FLIPBUF_SIZE)
		return;
	if((tty->flip.flag_buf_ptr == NULL) || 
	   (tty->flip.char_buf_ptr == NULL))
		return;
	tty->flip.count++;
	*tty->flip.flag_buf_ptr++ = 0;
	*tty->flip.char_buf_ptr++ = ch;
	tty_flip_buffer_push(tty);
}

int ssl_open(struct tty_struct *tty, struct file * filp)
{
	int line;

	line = MINOR(tty->device) - tty->driver.minor_start;
	if ((line < 0) || (line >= NR_PORTS))
		return -ENODEV;
	if(private[line].master_fd == -1){
		panic("serial line %d hasn't been assigned a pty", line);
	}
	if(tty == NULL) panic("NULL tty in ssl_open");
	private[line].tty = tty;
	return(0);
}

static void ssl_close(struct tty_struct *tty, struct file * filp)
{
	int line;

	line = MINOR(tty->device) - tty->driver.minor_start;
	return;
}

static int ssl_write(struct tty_struct * tty, int from_user,
		     const unsigned char *buf, int count)
{
	int line;

	line = MINOR(tty->device) - tty->driver.minor_start;
	if ((line < 0) || (line >= NR_PORTS))
		panic("Bad tty in ssl_put_char");
	if(private[line].master_fd == -1)
		panic("tty not opened in ssl_put_char");
	return(write(private[line].master_fd, buf, count));
}

static void ssl_put_char(struct tty_struct *tty, unsigned char ch)
{
	int line;

	line = MINOR(tty->device) - tty->driver.minor_start;
	if ((line < 0) || (line >= NR_PORTS))
		panic("Bad tty in ssl_put_char");
	if(private[line].master_fd == -1)
		panic("tty not opened in ssl_put_char");
	write(private[line].master_fd, &ch, sizeof(ch));
}

static void ssl_flush_chars(struct tty_struct *tty)
{
	return;
}

static int ssl_write_room(struct tty_struct *tty)
{
	return(16384);
}

static int ssl_chars_in_buffer(struct tty_struct *tty)
{
	return(0);
}

static void ssl_flush_buffer(struct tty_struct *tty)
{
	return;
}

static int ssl_ioctl(struct tty_struct *tty, struct file * file,
		     unsigned int cmd, unsigned long arg)
{
	int ret;

	ret = 0;
	switch(cmd){
	case TCGETS:
	case TCSETS:
	case TCFLSH:
	case TCSETSF:
	case TCSETSW:
	case TCGETA:
		ret = -ENOIOCTLCMD;
		break;
	default:
		printk("Unimplemented ioctl in ssl_ioctl : 0x%x\n", cmd);
		ret = -ENOIOCTLCMD;
		break;
	}
	return(ret);
}

static void ssl_throttle(struct tty_struct * tty)
{
	printk("Someone should implement ssl_throttle");
}

static void ssl_unthrottle(struct tty_struct * tty)
{
	printk("Someone should implement ssl_unthrottle");
}

static void ssl_set_termios(struct tty_struct *tty, 
			    struct termios *old_termios)
{
}

static void ssl_stop(struct tty_struct *tty)
{
	printk("Someone should implement ssl_stop");
}

static void ssl_start(struct tty_struct *tty)
{
	printk("Someone should implement ssl_start");
}

void ssl_hangup(struct tty_struct *tty)
{
	return;
}

extern void tty_register_devfs  (struct tty_driver *driver, unsigned int flags,
				 unsigned int minor);
extern void tty_unregister_devfs (struct tty_driver *driver, unsigned minor);

int ssl_init(void)
{
	unsigned long stack, sp;
	int i, pid;
	char dev[sizeof("/dev/ptyxx\0")] = "/dev/ptyxx";

	printk(KERN_INFO "Initializing software serial port version %d\n", 
	       ssl_version);
  
	/* Initialize the tty_driver structure */
	
	memset(&ssl_driver, 0, sizeof(struct tty_driver));
	ssl_driver.magic = TTY_DRIVER_MAGIC;
	ssl_driver.name = "serial/%d";
	ssl_driver.major = TTYAUX_MAJOR;
	ssl_driver.minor_start = 64;
	ssl_driver.num = NR_PORTS;
	ssl_driver.type = TTY_DRIVER_TYPE_SERIAL;
	ssl_driver.subtype = 0;
	ssl_driver.init_termios = tty_std_termios;
	ssl_driver.init_termios.c_cflag =
		B9600 | CS8 | CREAD | HUPCL | CLOCAL;
	ssl_driver.flags = TTY_DRIVER_REAL_RAW;
	ssl_driver.refcount = &ssl_refcount;
	ssl_driver.table = ssl_table;
	ssl_driver.termios = ssl_termios;
	ssl_driver.termios_locked = ssl_termios_locked;

	ssl_driver.open = ssl_open;
	ssl_driver.close = ssl_close;
	ssl_driver.write = ssl_write;
	ssl_driver.put_char = ssl_put_char;
	ssl_driver.flush_chars = ssl_flush_chars;
	ssl_driver.write_room = ssl_write_room;
	ssl_driver.chars_in_buffer = ssl_chars_in_buffer;
	ssl_driver.flush_buffer = ssl_flush_buffer;
	ssl_driver.ioctl = ssl_ioctl;
	ssl_driver.throttle = ssl_throttle;
	ssl_driver.unthrottle = ssl_unthrottle;
	ssl_driver.set_termios = ssl_set_termios;
	ssl_driver.stop = ssl_stop;
	ssl_driver.start = ssl_start;
	ssl_driver.hangup = ssl_hangup;
	if (tty_register_driver(&ssl_driver))
		panic("Couldn't register ssl driver\n");
	for(i=0;i<NR_PORTS;i++){
		private[i].master_fd = -1;
	}
	private[0].master_fd = getmaster(dev, 1);
	if(private[0].master_fd == -1){
		printk("serial line %d failed to allocate a pty\n", 0);
		return(-1);
	}
	printk("serial line %d assigned pty %s\n", 0, dev);
	ssl_add_fd(private[0].master_fd);
	stack = __get_free_page(GFP_KERNEL);
	if(stack == 0)
		panic("Out of memory in ssl_init");
	sp = stack + PAGE_SIZE - sizeof(void *);
	pid = ssl_thread(sp);
	printk("ssl receive thread is pid %d\n", pid);
	return(0);
}

__initcall(ssl_init);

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
