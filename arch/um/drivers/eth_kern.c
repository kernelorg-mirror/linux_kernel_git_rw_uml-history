#include <linux/config.h>
#include <linux/module.h>

#include <linux/kernel.h>
#include <linux/malloc.h>
#include <linux/init.h>

#include <linux/netdevice.h>
#include <linux/etherdevice.h>
#include <linux/skbuff.h>
#include <linux/spinlock.h>
#include <linux/in.h>

#include "user_util.h"
#include "eth_net.h"
#include "radix.h"

extern int uml_net_user_mac(void);
extern int uml_net_user_close(int);
extern int uml_net_user_open(struct sockaddr *, void *, int, int);
extern int uml_net_user_join(int, int);
extern int uml_net_user_tx(int, char *, int);
extern int uml_net_user_rx(int, char *, int);

#define MAC_NODE_NIBBLE 6
#define MAC_TREE_DEPTH 48

struct mac_node {
	RADIX_ENTRY(mac_node,MAC_NODE_NIBBLE) next;
	int action;
};

RADIX_HEAD(mac_tree,mac_node);

struct uml_net_private {
	spinlock_t lock;
	int socket;
        int net_num;
	struct net_device_stats stats;
	struct net_device *next;
	struct sockaddr addr;
};

static struct mac_tree mac_tree;
static struct net_device *uml_net_dev = NULL;

void uml_net_interrupt(int, void *, struct pt_regs *);

static int uml_net_rx(struct net_device *);
static int uml_net_open(struct net_device *);
static int uml_net_close(struct net_device *);
static int uml_net_set_mac(struct net_device *, void *);
static void uml_net_tx_timeout(struct net_device *dev);
static void uml_net_set_multicast_list(struct net_device *);
static int uml_net_ioctl(struct net_device *, struct ifreq *, int);
static int uml_net_start_xmit(struct sk_buff *, struct net_device *);
static struct net_device_stats *uml_net_get_stats(struct net_device *);
static int uml_net_insert_mac_tree(long long key,int value);

int __init uml_net_probe(void)
{
	struct net_device *dev = NULL;
	struct uml_net_private *lp;
	struct sockaddr_in *sin;
	long long key;
	char *priv;
	int i;

	RADIX_INIT(&mac_tree);
	if(uml_net_insert_mac_tree(0xffffffffffff,0)) return -1;

	for (i = 0; i < 4; i++) {

		dev = init_etherdev(NULL, 0);

		if (dev == NULL)
			return -ENOMEM;

		printk("User-mode Linux network interface 0.011 (%s)\n",
		       dev->name);

		if ((priv = kmalloc(sizeof(struct uml_net_private) + 15,
			GFP_KERNEL)) == NULL) {
			return -ENOMEM;
		}

		lp = (struct uml_net_private *)(((unsigned long)priv + 15)
			& ~15);

		memset(lp, 0, sizeof(struct uml_net_private));
		sin = (struct sockaddr_in *)&lp->addr;

		sin->sin_family = AF_INET;
		sin->sin_port = htons(UML_NET_PORT);
		sin->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		lp->net_num = 100;

		/* Fill in the generic fields of the device structure. */
		ether_setup(dev);

		dev->priv = lp;
		dev->open = uml_net_open;
		dev->hard_start_xmit = uml_net_start_xmit;
		dev->stop = uml_net_close;
		dev->get_stats = uml_net_get_stats;
		dev->set_multicast_list = uml_net_set_multicast_list;
		dev->tx_timeout = uml_net_tx_timeout;
		dev->set_mac_address = 0; // uml_net_set_mac;
		dev->do_ioctl = uml_net_ioctl;
		dev->watchdog_timeo = (HZ >> 1);
		lp->next = uml_net_dev;
		uml_net_dev = dev;

		spin_lock_init(&lp->lock);

		key = uml_net_user_mac();
		key <<= 16;
		memcpy(dev->dev_addr, &key, ETH_ALEN);
		uml_net_insert_mac_tree(key,dev->ifindex);
	}
	return 0;
}

static int uml_net_ioctl(struct net_device *dev, struct ifreq *ifr, int cmd)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;

	spin_lock(&lp->lock);

	if(dev->flags & IFF_UP) {
		spin_unlock(&lp->lock);
		return -EBUSY;
	}

	switch (cmd) {
		case SIOCDEVPRIVATE:
		{
			/* setting net number */
			lp->net_num = ifr->ifr_flags;
			break;
		}
		case SIOCDEVPRIVATE+1:
		{

			/* setting dst addr */
			if(ifr->ifr_dstaddr.sa_family) {
				memcpy(&lp->addr, &ifr->ifr_dstaddr,
					sizeof(struct sockaddr));
			}
			break;
		}
	}

	spin_unlock(&lp->lock);
	return 0;
}

static int uml_net_open(struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	int err = 0;

	spin_lock(&lp->lock);
	if(lp->socket) {
		spin_unlock(&lp->lock);
		return(-ENXIO);
	}
	lp->socket = uml_net_user_open(&lp->addr, (void *)dev, dev->irq,
		lp->net_num);

	if (lp->socket < 0) {
		printk("uml_net_open: failed(%d)\n", lp->socket);
		lp->socket = 0;
		spin_unlock(&lp->lock);
		return -ENETUNREACH;
	}

	dev->irq = UM_ETH_IRQ;
	if((err = um_request_irq(dev->irq, lp->socket, uml_net_interrupt,
		    SA_INTERRUPT | SA_SHIRQ, dev->name, dev)) != 0) {
		spin_unlock(&lp->lock);
		uml_net_user_close(lp->socket);
		printk("uml_net_open: failed to get irq(%d)\n", err);
		return -ENETUNREACH;
	}

	spin_unlock(&lp->lock);

	netif_start_queue(dev);

	return 0;
}

static void uml_net_tx_timeout(struct net_device *dev)
{
	printk("uml_net_tx_timeout enter\n");

	dev->trans_start = jiffies;
	netif_wake_queue(dev);

	printk("uml_net_tx_timeout exit\n");
}

static int uml_net_get_mac_node(long long key)
{
	int res = 0;
	int value = -1;
	RADIX_GET(&mac_tree,mac_node,next,MAC_NODE_NIBBLE,long long,
		key,48,action,value,res);
	if(res) {
		return -1;
	}
	return value;
}

static int uml_net_insert_mac_tree(long long key,int value)
{
	int res = 0;

	RADIX_INSERT(&mac_tree,mac_node,next,MAC_NODE_NIBBLE,long long,
		key,48,res);

	if(res) {
		return -1;
	}
	RADIX_SET(&mac_tree,mac_node,next,MAC_NODE_NIBBLE,long long,
		key,48,action,value,res);
	if(res) {
		return -1;
	}
	return 0;
}

static int uml_net_set_mac(struct net_device *dev, void *addr)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	struct sockaddr *hwaddr = (struct sockaddr *)addr;
	long long key = 0;

	memcpy(&key,hwaddr->sa_data,ETH_ALEN);
	uml_net_insert_mac_tree(key,dev->ifindex);

	spin_lock(&lp->lock);
	memcpy(dev->dev_addr, hwaddr->sa_data, ETH_ALEN);
	spin_unlock(&lp->lock);

	return 0;
}

static int uml_net_start_xmit(struct sk_buff *skb, struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	unsigned long flags;
	int size;

	netif_stop_queue(dev);

	spin_lock_irqsave(&lp->lock, flags);

	size = uml_net_user_tx(lp->socket, skb->data, skb->len);
	if (size == skb->len) {
		lp->stats.tx_packets++;
		lp->stats.tx_bytes += skb->len;
		dev->trans_start = jiffies;
		netif_start_queue(dev);
		/* this is normally done in the interrupt when tx finishes */
		netif_wake_queue(dev);
	} else {
		printk("uml_net_start_xmit: failed(%d)\n", size);
	}

	spin_unlock_irqrestore(&lp->lock, flags);

	dev_kfree_skb(skb);

	return 0;
}

void uml_net_interrupt(int irq, void *dev_id, struct pt_regs *regs)
{
	struct net_device *dev = (struct net_device *)dev_id;
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	int count = 0;
	int retval = 0;

	spin_lock(&lp->lock);

	while ((retval = uml_net_rx(dev)) > 0) {
		count++;
		if(count > 100) {
			break;
		}
	}

	spin_unlock(&lp->lock);

	if (retval < 0) {
		uml_net_close(dev);
	}
}

static int uml_net_rx(struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	unsigned char buffer[MAX_PACKET];
	struct sk_buff *skb;
	int pkt_len = 0;
	unsigned int value;
	long long key = 0;

	if ((pkt_len = uml_net_user_rx(lp->socket, buffer, MAX_PACKET)) > 0) {
		/*
		 * look at the dev flags and the dest MAC to determin if this
		 * frame is for us
		 */

		if (dev->flags & IFF_PROMISC) {
			goto uml_net_rx_accept;
		}

		memcpy(&key,buffer,ETH_ALEN);
		if ((key & 0x010000000000) && (dev->flags & IFF_ALLMULTI)) {
			goto uml_net_rx_accept;
		}

		value = uml_net_get_mac_node(key);
		if (value == dev->ifindex || value == 0) {
			goto uml_net_rx_accept;
		}

		goto uml_net_rx_drop;				/* No match */

uml_net_rx_accept:
		if ((skb = dev_alloc_skb(MAX_PACKET)) != NULL) {
			skb->dev = dev;
			skb_reserve(skb, 2);
			skb_put(skb, pkt_len);
			eth_copy_and_sum(skb, buffer, pkt_len, 0);

			skb->protocol = eth_type_trans(skb, dev);
			netif_rx(skb);

			lp->stats.rx_bytes += skb->len;
			lp->stats.rx_packets++;
		}
		return 1;
	} else if(pkt_len < 0) {
		return -1;
        }
	return 0;

uml_net_rx_drop:
	lp->stats.rx_dropped++;
	return 1;
}

static int uml_net_close(struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;

	netif_stop_queue(dev);

	spin_lock(&lp->lock);

	uml_net_user_close(lp->socket);
	lp->socket = 0;
	free_irq(dev->irq, dev);

	spin_unlock(&lp->lock);
	return 0;
}

static struct net_device_stats *uml_net_get_stats(struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	return &lp->stats;
}

static void uml_net_set_multicast_list(struct net_device *dev)
{
	if (dev->flags & IFF_PROMISC) {
		printk("%s: Promiscuous mode enabled.\n", dev->name);
	}
}
