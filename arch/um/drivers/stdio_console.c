#include "linux/posix_types.h"
#include <linux/tty.h>
#include "linux/types.h"
#include "linux/major.h"
#include "linux/kdev_t.h"
#include "linux/console.h"
#include "linux/string.h"
#include "linux/sched.h"
#include "linux/init.h"
#include "asm/current.h"
#include "asm/softirq.h"
#include "stdio_console.h"
#include "user_util.h"
#include "kern_util.h"

#define MAX_TTYS (8)

static struct tty_driver console_driver;
static struct tty_struct *console_table[MAX_TTYS];
static struct termios *console_termios[MAX_TTYS];
static struct termios *console_termios_locked[MAX_TTYS];
static int vt_fds[MAX_TTYS];
#ifdef notdef
static struct tty_struct *console_table;
static struct termios *console_termios;
static struct termios *console_termios_locked;
#endif
static int console_refcount;

static int con_open(struct tty_struct * tty, struct file * filp)
{
  int line;

  line = MINOR(tty->device) - tty->driver.minor_start;
  if(line != 0){
    if(vt_fds[line] == 0){
      vt_fds[line] = open_vt(line);
      add_input_request(INPUT_NEW_FD, vt_fds[line], stdio_rcv_proc);
    }
  }
  return(0);
}

static int con_write(struct tty_struct * tty, int from_user, 
		     const unsigned char *buf, int count)
{
  int line;

  line = MINOR(tty->device) - tty->driver.minor_start;
  stdio_write(vt_fds[line], buf, count);
  return(count);
}

static int write_room(struct tty_struct * tty)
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

int stdio_init(void)
{
  printk("Initializing stdio console driver\n");
  memset(&console_driver, 0, sizeof(struct tty_driver));
  console_driver.magic = TTY_DRIVER_MAGIC;
  console_driver.driver_name = "stdio console";
  console_driver.name = "tty";
  console_driver.major = TTY_MAJOR;
  console_driver.minor_start = 0;
  console_driver.num = 8;
  console_driver.type = TTY_DRIVER_TYPE_CONSOLE;
  console_driver.subtype = SYSTEM_TYPE_CONSOLE;
  console_driver.init_termios = tty_std_termios;
  console_driver.init_termios.c_oflag |= OCRNL;
  console_driver.flags = TTY_DRIVER_REAL_RAW;
  console_driver.refcount = &console_refcount;
  console_driver.table = console_table;
  console_driver.termios = console_termios;
  console_driver.termios_locked = console_termios_locked;
#ifdef notdef
  console_driver.table = &console_table;
  console_driver.termios = &console_termios;
  console_driver.termios_locked = &console_termios_locked;
#endif

  console_driver.open = con_open;
  console_driver.close = NULL;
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
  setup_fd(0);
  init_bh(CONSOLE_BH, input_handler);
  add_input_request(INPUT_NEW_FD, 0, stdio_rcv_proc);
  return(0);
}

__initcall(stdio_init);

static void console_write(struct console *console, const char *string, 
			  unsigned len)
{
  stdio_write(console->index, string, len);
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
	register_console(&stdiocons);
}

void stdio_receive_char(int fd, char ch)
{
  struct tty_struct *tty;
  int i;

  for(i=0;i<MAX_TTYS;i++){
    if(vt_fds[i] == fd) break;
  }
  if(i == MAX_TTYS){
    printk("Input received on unknown terminal - fd = %d\n", fd);
    return;
  }
  tty = console_table[i];
  if(tty == NULL) return;
  if(tty->flip.count >= TTY_FLIPBUF_SIZE) return;
  tty->flip.count++;
  *tty->flip.flag_buf_ptr++ = 0;
  *tty->flip.char_buf_ptr++ = ch;
  tty_flip_buffer_push(tty);
}
