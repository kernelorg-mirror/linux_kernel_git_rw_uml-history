/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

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

#define MAX_DEV (8)

static int blk_sizes[MAX_DEV] = { [ 0 ... MAX_DEV - 1 ] = 512 };

static int sizes[MAX_DEV] = { [ 0 ... MAX_DEV - 1 ] = 0 };

static struct block_device_operations fhd_blops = {
        open:		fhd_open,
        release:	fhd_release,
        ioctl:		fhd_ioctl,
};

static struct hd_struct	fhd_part[MAX_DEV] = 
{ [ 0 ... MAX_DEV - 1 ] = { 0, 0, 0, 0 } };

struct gendisk fhd_gendisk = {
	MAJOR_NR,		/* Major number */	
	"fhd",			/* Major name */
	0,			/* Bits to shift to get real from partition */
	1,			/* Number of partitions per real */
	fhd_part,		/* hd struct */
	sizes,   		/* block sizes */
	MAX_DEV,		/* number */
	NULL,           	/* internal */
	NULL,			/* next */
	&fhd_blops,		/* file operations */
};

extern struct {
	char *file;
	int count;
	int fd;
	int size;
	int openflags;
} ubd_dev[];

static struct hd_driveid fhd_id = {
        cyls:		0,
	heads:		128,
	sectors:	32,
};

static int fhd_setup(char *str)
{
	int n;
	int openflags = O_RDWR;

	printk("The device name \"fhd\" is now obsolete.\n");
	printk("You should start using \"ubd\" on the command "
	       "line.\n");
	printk("In your fstab file, replace /dev/disk/* with "
	       "/dev/ubd/* (with devfs)\n");
	printk("or /dev/fhd* with /dev/ubd* (without devfs)\n");
	printk("If you're not using devfs, you should also do a "
	       "bunch of\n");
	printk("\tmknod /dev/ubd? b 98 ?\n");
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
	ubd_dev[n].file = str;
	ubd_dev[n].openflags = openflags;
	return(1);
}

__setup("fhd", fhd_setup);

static int fhd_fakehd(char *str)
{
	printk("fakehd : Changing fhd_gendisk.major_name to \"hd\".\n");
	fhd_gendisk.major_name = "hd";
	return(1);
}

__setup("fakehd", fhd_fakehd);

int fhd_init(void)
{
        int i;
	char name[6];
	devfs_handle_t devfs_handle;

	devfs_handle = devfs_mk_dir (NULL, "disk", 0, NULL);
	if (devfs_register_blkdev(MAJOR_NR, "fhd", &fhd_blops)) {
		printk("fhd: unable to get major %d\n", MAJOR_NR);
		return -1;
	}
	blk_init_queue(BLK_DEFAULT_QUEUE(MAJOR_NR), DEVICE_REQUEST);
	read_ahead[MAJOR_NR] = 8;		/* 8 sector (4kB) read-ahead */
	blksize_size[MAJOR_NR] = blk_sizes;
	for(i=0;i<MAX_DEV;i++){
  	        if(ubd_dev[i].file == NULL) continue;
		fhd_part[i].start_sect = 0;
		fhd_part[i].nr_sects = ubd_dev[i].size / blk_sizes[i];
		sizes[i] = fhd_part[i].nr_sects;
		sprintf(name, "%d", i);
		devfs_register (devfs_handle, name, 0, DEVFS_FL_DEFAULT, 
				MAJOR_NR, i,
				S_IFBLK | S_IRUSR | S_IWUSR | S_IRGRP |S_IWGRP,
				0, 0, &fhd_blops, NULL);
	}
	fhd_gendisk.next = gendisk_head;
	gendisk_head = &fhd_gendisk;	
	return 0;
}

__initcall(fhd_init);

static int fhd_open(struct inode * inode, struct file * filp)
{
	int n;

	n =  DEVICE_NR(inode->i_rdev);
	if(n > MAX_DEV)
		return -ENODEV;
	if(ubd_dev[n].count == 0){
		if((ubd_dev[n].fd = open_fhd_fs(ubd_dev[n].file,
						&ubd_dev[n].openflags)) < 0){
			printk("fhd%d: Can't open \"%s\":\n", n, 
			       ubd_dev[n].file);
			printk("%s\n", strerror(-ubd_dev[n].fd));
		}
	}
	if(ubd_dev[n].fd < 0)
	        return -ENODEV;
	ubd_dev[n].count++;
	if ((filp->f_mode & FMODE_WRITE) && 
	    (ubd_dev[n].openflags == O_RDONLY)){
	        if(--ubd_dev[n].count == 0) close(ubd_dev[n].fd);
	        return -EROFS;
	}
	return(0);
}

static int fhd_release(struct inode * inode, struct file * file)
{
        int n;

	n =  DEVICE_NR(inode->i_rdev);
	if(n > MAX_DEV)
		return -ENODEV;
	if(--ubd_dev[n].count == 0) close(ubd_dev[n].fd);
	return(0);
}

extern struct semaphore ubd_sem;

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
			down(&ubd_sem);
			if(lseek_fhd_fs(ubd_dev[dev].fd, block << 9) == -1){
				printk("Error seeking in do_fhd_request\n");
				end_request(0);
			}
			else if(read_fhd_fs(ubd_dev[dev].fd, CURRENT->buffer, nsect << 9) == -1){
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
			up(&ubd_sem);
		}
		else if (CURRENT->cmd == WRITE) {
			down(&ubd_sem);
			if(lseek_fhd_fs(ubd_dev[dev].fd, block << 9) == -1){
				printk("Error seeking in do_fhd_request\n");
				end_request(0);
			}
			else if(write_fhd_fs(ubd_dev[dev].fd, CURRENT->buffer, 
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
			up(&ubd_sem);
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
		g.cylinders = ubd_dev[dev].size / (128 * 32);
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
		put_user(ubd_dev[dev].size >> 9, (long *) arg);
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
		fhd_id.cyls = ubd_dev[dev].size / (128 * 32);
		if (copy_to_user((char *) arg, (char *) &fhd_id, 
				 sizeof(fhd_id)))
			return -EFAULT;
		return 0;

	default:
		return -EINVAL;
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
