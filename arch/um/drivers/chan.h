/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __TTY_H__
#define __TTY_H__

struct io_chan {
	enum { XTERM, PTY, SOCKET, FD, TTY, FILE_CHAN } type;
	int in_fd;
	int out_fd;
	int hung_up;
	int opened;
	int init_pri;
	union {
		struct {
			int pid;
			int line;
			char *title;
		} xterm;
		struct {
			void (*announce)(char *dev_name, int dev);
			int dev;
		} pty;
		char *tty;
		struct {
			int listen_sock;
			int port;
			int connected;
			int (*irq_setup)(int fd, void *data);
			void *irq_data;
		} sock;
	} data;
};

#ifdef notdef
struct io_chan {
	struct chan in;
	struct chan out;
};
#endif

#define INIT_STATIC (0)
#define INIT_ALL (1)
#define INIT_ONE (2)

#define PTY_CHAN_INIT(announce, data, pri) \
	{ PTY, -1, -1, 1, 0, pri, { pty: { announce, data } } }
#define XTERM_CHAN_INIT(n, title, pri) \
        { XTERM, -1, -1, 0, 0, pri, { xterm: { -1, n, title } } }
#define STDIO_CHAN_INIT(pri) { FD, 0, 1, 0, 0, pri, { } }
#define TTY_CHAN_INIT(dev, pri) { TTY, -1, -1, 0, 0, pri, { tty: dev } }
#define SOCK_CHAN_INIT(port, pri) \
	{ SOCKET, -1, -1, 0, 0, pri, { sock: { 0, port, 0, NULL, NULL } } }

struct chan_opts {
	void (*announce)(char *dev_name, int dev);
	int dev;
	char *xterm_title;
};

extern int tty_read(struct io_chan *chan, void *tty);
extern void tty_eof(void *tty_ptr, int *hung_up);
extern void tty_interrupt(struct io_chan *chan, void *tty_ptr, int count);
extern void tty_receive_char(void *tty_ptr, char ch);
extern int open_chan(struct io_chan *chan, 
		     int (*irq_setup)(int fd, void *data), void *data);
extern int open_fd(struct io_chan *chan);
extern int open_xterm(struct io_chan *chan);
extern int open_pty(struct io_chan *chan);
extern int open_tty(struct io_chan *chan);
extern int open_socket(struct io_chan *chan);
extern int write_chan(struct io_chan *chan, const char *buf, int len);
extern int parse_chan(char *str, int device, struct io_chan *chan, int pri,
		      struct chan_opts *opts);
extern void accept_connection(struct io_chan *chan);

#endif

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
