#include "asm/fhd_user.h"
#define MAJOR_NR FHD_MAJOR
#include "linux/blk.h"
#include "linux/blkdev.h"
#include "linux/hdreg.h"
#include "linux/init.h"
#include "linux/devfs_fs_kernel.h"
#include "asm/segment.h"
#include "asm/uaccess.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

static int fhd_open(struct inode * inode, struct file * filp);
static int fhd_release(struct inode * inode, struct file * file);
static int fhd_ioctl(struct inode * inode, struct file * file,
		      unsigned int cmd, unsigned long arg);

static struct block_device_operations fhd_blops = {
        open:		fhd_open,
        release:	fhd_release,
        ioctl:		fhd_ioctl,
};

#define MAX_DEV (8)

static struct {
  char *file;
  int fd;
  int size;
  int openflags;
} fhd_dev[MAX_DEV] = { { "root_fs", -1, 0, O_RDWR }, 
		       [ 1 ... MAX_DEV - 1 ] = { NULL, -1, -1, O_RDWR } };

static int blk_sizes[MAX_DEV] = { [ 0 ... MAX_DEV - 1 ] = 512 };

static devfs_handle_t devfs_handle = NULL;

static int fhd_setup(char *str)
{
  int n;
  int openflags = O_RDWR;

  n = *str++;
  if(n < '0'){
    printk("fhd_setup : index out of range\n");
    return(1);
  }
  n -= '0';
  if(n >= MAX_DEV){
    printk("fhd_setup : index out of range\n");
    return(1);
  }
  if (*str == 'r') {
    openflags = O_RDONLY;
    str++;
  }
  if(*str++ != '='){
    printk("fhd_setup : Expected '='\n");
    return(1);
  }
  fhd_dev[n].file = str;
  fhd_dev[n].openflags = openflags;
  return(1);
}

__setup("fhd", fhd_setup);

int fhd_init(void)
{
        int i;
	char name[6];

	devfs_handle = devfs_mk_dir (NULL, "disk", 0, NULL);
	if (devfs_register_blkdev(MAJOR_NR, "fhd", &fhd_blops)) {
		printk("fhd: unable to get major %d\n",MAJOR_NR);
		return -1;
	}
	blk_init_queue(BLK_DEFAULT_QUEUE(MAJOR_NR), DEVICE_REQUEST);
	read_ahead[MAJOR_NR] = 8;		/* 8 sector (4kB) read-ahead */
	blksize_size[MAJOR_NR] = blk_sizes;
	for(i=0;i<MAX_DEV;i++){
  	        if(fhd_dev[i].file == NULL) continue;
		if((fhd_dev[i].fd = open_fhd_fs(fhd_dev[i].file,
						&fhd_dev[i].openflags)) < 0){
			  printk("fhd%d: Can't open \"%s\":\n", i, 
				 fhd_dev[i].file);
			  printk("%s\n", strerror(-fhd_dev[i].fd));
			  continue;
		}
		fhd_dev[i].size = file_size(fhd_dev[i].file);
		sprintf(name, "%d", i);
		devfs_register (devfs_handle, name, 0, DEVFS_FL_DEFAULT, 
				MAJOR_NR, i,
				S_IFBLK | S_IRUSR | S_IWUSR | S_IRGRP |S_IWGRP,
				0, 0, &fhd_blops, NULL);
	}
	return 0;
}

__initcall(fhd_init);

static int fhd_open(struct inode * inode, struct file * filp)
{
	int target;

	target =  DEVICE_NR(inode->i_rdev);
	if(target > MAX_DEV)
		return -ENODEV;
	if(fhd_dev[target].fd < 0)
	        return -ENODEV;
	if ((filp->f_mode & FMODE_WRITE) && 
	    (fhd_dev[target].openflags == O_RDONLY))
	        return -EROFS;
	return(0);
}

static int fhd_release(struct inode * inode, struct file * file)
{
  return(0);
}

DECLARE_MUTEX(fhd_sem);

static void do_fhd_request(request_queue_t * q)
{
  int block, nsect, dev;

  if (!QUEUE_EMPTY && CURRENT->rq_status == RQ_INACTIVE) return;
  INIT_REQUEST;
  while(!QUEUE_EMPTY){
    block = CURRENT->sector;
    nsect = CURRENT->current_nr_sectors;
    dev = MINOR(CURRENT->rq_dev);
    if (CURRENT->cmd == READ) {
      down(&fhd_sem);
      if(lseek_fhd_fs(fhd_dev[dev].fd, block << 9) == -1){
	printk("Error seeking in do_fhd_request\n");
	end_request(0);
      }
      else if(read_fhd_fs(fhd_dev[dev].fd, CURRENT->buffer, nsect << 9) == -1){
	printk("Error reading in do_fhd_request\n");
	end_request(0);
      }
      else {
	CURRENT->sector += nsect;
	CURRENT->buffer += nsect << 9;
	CURRENT->errors = 0;
	CURRENT->nr_sectors -= nsect;
	CURRENT->current_nr_sectors = 0;
	end_request(1);
      }
      up(&fhd_sem);
    }
    else if (CURRENT->cmd == WRITE) {
      down(&fhd_sem);
      if(lseek_fhd_fs(fhd_dev[dev].fd, block << 9) == -1){
	printk("Error seeking in do_fhd_request\n");
	end_request(0);
      }
      else if(write_fhd_fs(fhd_dev[dev].fd, CURRENT->buffer, 
			   nsect << 9) == -1){
	printk("Error writing in do_fhd_request\n");
	end_request(0);
      }
      else {
	CURRENT->sector += nsect;
	CURRENT->buffer += nsect << 9;
	CURRENT->errors = 0;
	CURRENT->nr_sectors -= nsect;
	CURRENT->current_nr_sectors = 0;
	end_request(1);
      }
      up(&fhd_sem);
    }
  }
}

static int fhd_ioctl(struct inode * inode, struct file * file,
		      unsigned int cmd, unsigned long arg)
{
	struct hd_geometry *loc = (struct hd_geometry *) arg;
	int dev, err;

	if ((!inode) || !(inode->i_rdev))
		return -EINVAL;
	dev = DEVICE_NR(inode->i_rdev);
	if (dev > MAX_DEV)
		return -EINVAL;
	switch (cmd) {
	        struct hd_geometry g;
		case HDIO_GETGEO:
			if (!loc)  return -EINVAL;
			g.heads = 128;
			g.sectors = 32;
			g.cylinders = fhd_dev[dev].size / (128 * 32);
			g.start = 2;
			return copy_to_user(loc, &g, sizeof g) ? -EFAULT : 0; 
		case BLKRASET:
			KERN_UNTESTED();
			if(!suser())  return -EACCES;
			if(arg > 0xff) return -EINVAL;
			read_ahead[MAJOR(inode->i_rdev)] = arg;
			return 0;
		case BLKRAGET:
			KERN_UNTESTED();
			if (!arg)  return -EINVAL;
			err = verify_area(VERIFY_WRITE, (long *) arg, sizeof(long));
			if (err)
				return err;
			return 0;
         	case BLKGETSIZE:   /* Return device size */
			if (!arg)  return -EINVAL;
			err = verify_area(VERIFY_WRITE, (long *) arg, sizeof(long));
			if (err)
				return err;
			put_user(fhd_dev[dev].size >> 9, (long *) arg);
			return 0;
		case BLKFLSBUF:
			KERN_UNTESTED();
			if(!suser())  return -EACCES;
			return 0;

		case BLKRRPART: /* Re-read partition tables */
			return 0; /* revalidate_hddisk(inode->i_rdev, 1); */

		case HDIO_SET_UNMASKINTR:
			KERN_UNTESTED();
			if (!suser()) return -EACCES;
			if ((arg > 1) || (MINOR(inode->i_rdev) & 0x3F))
				return -EINVAL;
			return 0;

                case HDIO_GET_UNMASKINTR:
			KERN_UNTESTED();
			if (!arg)  return -EINVAL;
			err = verify_area(VERIFY_WRITE, (long *) arg, sizeof(long));
			if (err)
				return err;
			return 0;

                case HDIO_GET_MULTCOUNT:
			KERN_UNTESTED();
			if (!arg)  return -EINVAL;
			err = verify_area(VERIFY_WRITE, (long *) arg, sizeof(long));
			if (err)
				return err;
			return 0;

		case HDIO_SET_MULTCOUNT:
			KERN_UNTESTED();
			if (!suser()) return -EACCES;
			if (MINOR(inode->i_rdev) & 0x3F) return -EINVAL;
			return 0;

		case HDIO_GET_IDENTITY:
			KERN_UNTESTED();
			if (!arg)  return -EINVAL;
			return 0;

		default:
			return -EINVAL;
	}
}
