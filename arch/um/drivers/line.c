/* 
 * Copyright (C) 2001 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/sched.h"
#include "chan_kern.h"
#include "line.h"

void line_interrupt(int irq, void *data, struct pt_regs *unused)
{
	struct line *dev = data;

	if(dev->count > 0) chan_interrupt(&dev->chan_list, dev->tty);
}

int line_open(struct line *lines, int n, struct tty_struct *tty, 
	      int (*setup_irq)(int fd, int input, int output, void *data),
	      struct chan_opts *opts)
{
	struct line *line = &lines[n];
	int err = 0;

	down(&line->sem);
	if(line->count == 0){
		if(!line->valid){
			err = -ENODEV;
			goto out;
		}
		if(list_empty(&line->chan_list)){
			err = parse_chan_pair(line->init_str, &line->chan_list,
					      line->init_pri, n, opts);
			if(err) goto out;
			err = open_chan(&line->chan_list);
			if(err) goto out;
		}
		enable_chan(&line->chan_list, setup_irq, line);
	}
	/* This is outside the if because the initial console is opened
	 * with tty == NULL
	 */
	line->tty = tty;
	if(tty != NULL) tty->driver_data = line;

	line->count++;
 out:
	up(&line->sem);
	return(err);
}

void line_close(struct line *lines, int n)
{
	struct line *line = &lines[n];

	line->count--;
	if(line->count == 0){
		disable_chan(&line->chan_list);
		line->tty = NULL;
	}
}

void line_setup(struct line *lines, int num, char *init)
{
	int i, n;
	char *end;

	if(*init == '=') n = -1;
	else {
		n = simple_strtoul(init, &end, 0);
		if(*end != '='){
			printk(KERN_ERR "line_setup failed to parse \"%s\"\n", 
			       init);
			return;
		}
		init = end;
	}
	init++;
	if(n == -1){
		for(i = 0; i < num; i++){
			if(lines[i].init_pri <= INIT_ALL){
				lines[i].init_pri = INIT_ALL;
				if(!strcmp(init, "none")) lines[i].valid = 0;
				else lines[i].init_str = init;
			}
		}
	}
	else if(lines[n].init_pri <= INIT_ONE){
		lines[n].init_pri = INIT_ONE;
		if(!strcmp(init, "none")) lines[n].valid = 0;
		else lines[n].init_str = init;
	}
}

struct list_head winch_regs = LIST_HEAD_INIT(winch_regs);

void register_winch(struct winch_lines *lines)
{
	list_add(&lines->list, &winch_regs);
}

void run_winch_handlers(void)
{
	struct list_head *ele;
	struct winch_lines *lines;
	struct line *line;
	int i;

	list_for_each(ele, &winch_regs){
		lines = list_entry(ele, struct winch_lines, list);
		for(i = 0; i < lines->nlines; i++){
			line = &lines->lines[i];
			if((line->count > 0) && (line->tty != NULL) &&
			   chan_window_size(&line->chan_list, 
					    &line->tty->winsize.ws_row, 
					    &line->tty->winsize.ws_col))
				kill_pg(line->tty->pgrp, SIGWINCH, 1);
		}
	}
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
