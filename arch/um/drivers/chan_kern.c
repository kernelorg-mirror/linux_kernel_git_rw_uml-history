/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <linux/stddef.h>
#include <linux/tty.h>
#include <asm/irq.h>
#include "chan.h"
#include "user_util.h"
#include "kern.h"

void tty_interrupt(struct io_chan *chan, void *tty_ptr, int count)
{
	struct tty_struct *tty = tty_ptr;
	int n;

	if(count == 0) return;
	n = tty_read(chan, tty);
	if(n > 0) chan->hung_up = 0;
	if(n >= 0) reactivate_fd(chan->in_fd);
}

void tty_eof(void *tty_ptr, int *hung_up)
{
	struct tty_struct *tty = tty_ptr;

	if(tty == NULL) return;
	if(!*hung_up) tty_hangup(tty);
	*hung_up = 1;
}

void tty_receive_char(void *tty_ptr, char ch)
{
	struct tty_struct *tty = tty_ptr;

	if(tty == NULL) return;
	if (tty->flip.count >= TTY_FLIPBUF_SIZE)
		return;
	if((tty->flip.flag_buf_ptr == NULL) || 
	   (tty->flip.char_buf_ptr == NULL))
		return;
	tty->flip.count++;
	*tty->flip.flag_buf_ptr++ = TTY_NORMAL;
	*tty->flip.char_buf_ptr++ = ch;
	tty_flip_buffer_push(tty);
}

static void accept_interrupt(int irq, void *dev, struct pt_regs *unused)
{
	accept_connection(dev);
}

static int setup_accept_irq(int fd, void *data)
{
	return(um_request_irq(ACCEPT_IRQ, fd, accept_interrupt, 
			      SA_INTERRUPT | SA_SHIRQ, "socket", data));
}

int open_chan(struct io_chan *chan, int (*irq_setup)(int fd, void *data),
	      void *data)
{
	int err;

	if(chan->opened) return(0);
	switch(chan->type){
	case XTERM:
		err = open_xterm(chan);
		break;
	case PTY:
		err = open_pty(chan);
		break;
	case TTY:
		err = open_tty(chan);
		break;
	case FD:
		err = open_fd(chan);
		break;
	case SOCKET:
		err = open_socket(chan);
		chan->data.sock.irq_setup = irq_setup;
		chan->data.sock.irq_data = data;
		irq_setup = setup_accept_irq;
		data = chan;
		break;
	default:
		printk("open_chan : Unknown channel type - %d\n", chan->type);
		err = -ENODEV;
		break;
	}
	if(err) return(err);
	if(irq_setup) err = (*irq_setup)(chan->in_fd, data);
	if(err) return(err);
	chan->opened = 1;
	return(0);
}

int write_chan(struct io_chan *chan, const char *buf, int len)
{
	int n;

	if(chan->out_fd == -1) return(-ENODEV);
	n = write(chan->out_fd, buf, len);
	if(n < 0) return(-errno);
	return(n);
}

int parse_chan(char *str, int device, struct io_chan *chan, int pri, 
	       struct chan_opts *opts)
{
	if(!strncmp(str, "pty", strlen("pty"))){
		if(pri > chan->init_pri)
			*chan = ((struct io_chan) 
				 PTY_CHAN_INIT(opts->announce, 
					       opts->dev, pri));
	}
	else if(!strncmp(str, "tty", strlen("tty"))){
		char *tty_name;

		tty_name = &str[strlen("tty")];
		if(*tty_name != ':'){
			printk("parse_chan : channel type 'tty' must "
			       "specify a device\n");
			return(-1);
		}
		tty_name++;
		if(pri > chan->init_pri)
			*chan = ((struct io_chan) 
				 TTY_CHAN_INIT(tty_name, pri));
	}
	else if(!strncmp(str, "xterm", strlen("xterm"))){
		if(pri > chan->init_pri)
			*chan = ((struct io_chan) 
				 XTERM_CHAN_INIT(device, opts->xterm_title, 
						 pri));
	}
	else if(!strncmp(str, "socket", strlen("socket"))){
		char *sock;
		int n;

		sock = &str[strlen("socket")];
		if(*sock != ':'){
			printk("parse_chan : channel type 'socket' must "
			       "specify a socket\n");
			return(-1);
		}
		sock++;
		n = simple_strtoul(sock, NULL, 0);
		if(n == 0){
			printk("parse_chan : invalid socket number - '%s'\n",
			       sock);
			return(-1);
		}
		if(pri > chan->init_pri)
			*chan = ((struct io_chan) 
				 SOCK_CHAN_INIT(n, pri));
	}
	else {
		printk("parse_chan couldn't parse \"%s\"\n", str);
		return(-1);
	}
	chan->init_pri = pri;
	return(0);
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
