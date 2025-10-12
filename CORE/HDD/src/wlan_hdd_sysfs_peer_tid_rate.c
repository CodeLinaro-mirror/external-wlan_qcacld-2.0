/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

/**
 * DOC: wlan_hdd_sysfs_peer_tid_rate.c
 *
 * WLAN Host Device Driver implementation to create sysfs peer_tid_rate
 */

#include <wlan_hdd_sysfs_peer_tid_rate.h>
#include <wlan_hdd_main.h>
#include <wma.h>
#include <qdf_crypto.h>

#define MAX_TID_VALUE			7
#define MAX_TID_SIZE_FOR_CUSTOM		2
#define MAX_SYSFS_PEER_TID_RATE_SIZE	256

#define MAC_ADDR_REF(a) \
	(((uintptr_t)NULL != (uintptr_t)(a)) ? (a)[0] : 0), \
	(((uintptr_t)NULL != (uintptr_t)(a)) ? (a)[1] : 0), \
	(((uintptr_t)NULL != (uintptr_t)(a)) ? (a)[2] : 0), \
	(((uintptr_t)NULL != (uintptr_t)(a)) ? (a)[3] : 0), \
	(((uintptr_t)NULL != (uintptr_t)(a)) ? (a)[4] : 0), \
	(((uintptr_t)NULL != (uintptr_t)(a)) ? (a)[5] : 0)

struct peer_tid_info_table {
	uint8_t macaddr[6];
	struct wmi_host_peer_tid_rate tid_rates[MAX_TID_SIZE_FOR_CUSTOM];
	uint8_t entry_count;
};

struct peer_tid_info_table peer_tid_table;

static void
hdd_add_tid_rate_peer(struct wmi_host_peer_tid_rate *tid_rate)
{
	uint8_t i;

	if (peer_tid_table.entry_count != 0 &&
	    memcmp(tid_rate->peer_mac, peer_tid_table.macaddr, QDF_MAC_ADDR_SIZE)) {
		hddLog(VOS_TRACE_LEVEL_DEBUG,
		       FL("Only 1 peer mac is supported"));
		return;
	}

	if (peer_tid_table.entry_count == 0)
		vos_mem_copy(peer_tid_table.macaddr, tid_rate->peer_mac,
			     sizeof(peer_tid_table.macaddr));

	/* found same mac addr peer, then to find the same tid entry */
	for (i = 0; i < MAX_TID_SIZE_FOR_CUSTOM; i++) {
		if (peer_tid_table.tid_rates[i].valid &&
		    peer_tid_table.tid_rates[i].tid == tid_rate->tid) {
			/* entry already exist, just update it */
			vos_mem_copy(&peer_tid_table.tid_rates[i],
				     tid_rate, sizeof(*tid_rate));
			return;
		}
	}

	/* not found same tid entry, fill in a new entry */
	for (i = 0; i < MAX_TID_SIZE_FOR_CUSTOM; i++) {
		if (!peer_tid_table.tid_rates[i].valid) {
			vos_mem_copy(&peer_tid_table.tid_rates[i],
				     tid_rate, sizeof(*tid_rate));
			peer_tid_table.tid_rates[i].valid = true;
			peer_tid_table.entry_count++;
			hddLog(VOS_TRACE_LEVEL_DEBUG,
			       FL("fill new tid: %d mac: %02x:%02x:%02x:%02x:%02x:%02x"),
			       tid_rate->tid,
			       MAC_ADDR_REF(tid_rate->peer_mac));
			break;
		}
	}
}

static void
hdd_remove_tid_rate_peer(uint32_t tid, const uint8_t *macaddr)
{
	int i;

	if (!peer_tid_table.entry_count ||
	    memcmp(macaddr, peer_tid_table.macaddr, QDF_MAC_ADDR_SIZE))
		return;

	for (i = 0; i < MAX_TID_SIZE_FOR_CUSTOM; i++) {
		if (peer_tid_table.tid_rates[i].valid &&
		    peer_tid_table.tid_rates[i].tid == tid) {
			peer_tid_table.tid_rates[i].valid = false;
			vos_mem_zero(&peer_tid_table.tid_rates[i],
				     sizeof(peer_tid_table.tid_rates[i]));
			peer_tid_table.entry_count--;
			hddLog(VOS_TRACE_LEVEL_DEBUG,
			       FL("remove tid: %d, peer: %02x:%02x:%02x:%02x:%02x:%02x"),
			       tid, MAC_ADDR_REF(macaddr));
		}
	}
}

static void
hdd_update_tid_rate_peer_table(struct wmi_host_peer_tid_rate *tid_rate)
{
	if (!tid_rate->on_off)
		hdd_remove_tid_rate_peer(tid_rate->tid, tid_rate->peer_mac);
	else
		hdd_add_tid_rate_peer(tid_rate);
}

void hdd_clear_tid_rate_peer_table(void)
{
	int i;

	vos_mem_zero(&peer_tid_table, sizeof(peer_tid_table));

	for (i = 0; i < MAX_TID_SIZE_FOR_CUSTOM; i++)
		peer_tid_table.tid_rates[i].valid = false;
}

static ssize_t
__hdd_sysfs_peer_tid_rate_show(struct net_device *net_dev, char *buf)
{
	uint32_t ret = 0;
	uint32_t size = PAGE_SIZE;
	uint8_t i, n;

	ret = scnprintf(buf, size, "tid peer_mac_addr     on_off bw retry");
	ret += scnprintf(buf + ret, size - ret, " rate_num rate_code_x\n");

	for (i = 0; i < MAX_TID_SIZE_FOR_CUSTOM; i++) {
		if (!peer_tid_table.tid_rates[i].valid)
			continue;

		ret += scnprintf(buf + ret, size - ret,
				 "%-3u %02x:%02x:%02x:%02x:%02x:%02x"
				 " %-6u %-2u %-5u %-8u",
				 peer_tid_table.tid_rates[i].tid,
				 MAC_ADDR_REF(
				 peer_tid_table.tid_rates[i].peer_mac),
				 peer_tid_table.tid_rates[i].on_off,
				 peer_tid_table.tid_rates[i].bw,
				 peer_tid_table.tid_rates[i].retry_count,
				 peer_tid_table.tid_rates[i].num_rate_code);
		for (n = 0; n < peer_tid_table.tid_rates[i].num_rate_code; n++)
			ret += scnprintf(
				buf + ret, size - ret,
				" 0x%-X",
				peer_tid_table.tid_rates[i].rate_codes[n]);
		ret += scnprintf(buf + ret, size - ret, "\n");
	}

	return ret;
}

static ssize_t
hdd_sysfs_peer_tid_rate_show(struct device *dev,
			     struct device_attribute *attr,
			     char *buf)
{
	struct net_device *net_dev = container_of(dev, struct net_device, dev);
	ssize_t err_size;

	vos_ssr_protect(__func__);
	err_size = __hdd_sysfs_peer_tid_rate_show(net_dev, buf);
	vos_ssr_unprotect(__func__);

	return err_size;
}

static int
hdd_sysfs_validate_and_copy_buf(char *dest_buf, size_t dest_buf_size,
				char const *source_buf, size_t source_buf_size)
{
	if (source_buf_size > (dest_buf_size - 1)) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("Command length is larger than %zu bytes"),
		       dest_buf_size);
		return -EINVAL;
	}

	/* sysfs already provides kernel space buffer so copy from user
	 * is not needed. Doing this extra copy operation just to ensure
	 * the local buf is properly null-terminated.
	 */
	strscpy(dest_buf, source_buf, dest_buf_size);
	/* default 'echo' cmd takes new line character to here */
	if (dest_buf[source_buf_size - 1] == '\n')
		dest_buf[source_buf_size - 1] = '\0';

	return 0;
}

static ssize_t
__hdd_sysfs_peer_tid_rate_store(struct net_device *net_dev,
				char const *buf, size_t count)
{
	char buf_local[MAX_SYSFS_PEER_TID_RATE_SIZE];
	char *sptr, *token;
	int ret, i;
	struct wmi_host_peer_tid_rate *tid_rate;
	struct hdd_adapter_s *adapter;
	vos_msg_t msg = {0};

	adapter = (hdd_adapter_t *) netdev_priv(net_dev);
	if (!adapter || adapter->magic != WLAN_HDD_ADAPTER_MAGIC)
		return -EINVAL;

	ret = hdd_sysfs_validate_and_copy_buf(buf_local, sizeof(buf_local),
					      buf, count);

	if (ret) {
		hddLog(VOS_TRACE_LEVEL_ERROR, FL("invalid input"));
		return ret;
	}

	tid_rate = vos_mem_malloc(sizeof(*tid_rate));
	if (NULL == tid_rate) {
		hddLog(LOGE, FL("vos_mem_alloc failed for tid_rate"));
		return -ENOMEM;
	}
	vos_mem_zero(tid_rate, sizeof(*tid_rate));
	tid_rate->vdev_id = adapter->sessionId;

	hddLog(VOS_TRACE_LEVEL_DEBUG,
	       FL("peer_tid_rate: count %zu buf_local:(%s) net_devname %s"),
	       count, buf_local, net_dev->name);

	sptr = buf_local;
	/* Get peer mac address */
	for (i = 0; i < QDF_MAC_ADDR_SIZE; i++) {
		token = strsep(&sptr, " ");
		if (!token) {
			hddLog(VOS_TRACE_LEVEL_ERROR,
			       FL("peer mac address error"));
			return -EINVAL;
		}
		if (kstrtou8(token, 0, &tid_rate->peer_mac[i])) {
			hddLog(VOS_TRACE_LEVEL_ERROR,
			       FL("peer mac address kstrtou8 error"));
			return -EINVAL;
		}
	}

	/* Get tid */
	token = strsep(&sptr, " ");
	if (!token) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("Get tid token fail"));
		return -EINVAL;
	}
	if (kstrtou32(token, 0, &tid_rate->tid)) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("tid kstrtou32 fail"));
		return -EINVAL;
	}

	if (tid_rate->tid > MAX_TID_VALUE) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("Invalid TID value %d, max TID is %d"),
		       tid_rate->tid, MAX_TID_VALUE);
		return -EINVAL;
	}

	/* Get on_off */
	token = strsep(&sptr, " ");
	if (!token) {
		return -EINVAL;
	}
	if (kstrtou32(token, 0, &tid_rate->on_off)) {
		return -EINVAL;
	}
	if (!tid_rate->on_off)
		goto send;

	/* Get band width */
	token = strsep(&sptr, " ");
	if (!token) {
		return -EINVAL;
	}
	if (kstrtou32(token, 0, &tid_rate->bw)) {
		return -EINVAL;
	}

	if (tid_rate->bw >= CH_WIDTH_INVALID) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("Invalid band width %d, max band width index is %d"),
		       tid_rate->bw, CH_WIDTH_INVALID - 1);
		return -EINVAL;
	}

	/* Get retry count */
	token = strsep(&sptr, " ");
	if (!token) {
		return -EINVAL;
	}
	if (kstrtou32(token, 0, &tid_rate->retry_count)) {
		return -EINVAL;
	}

	/* Get rate_num */
	token = strsep(&sptr, " ");
	if (!token) {
		return -EINVAL;
	}
	if (kstrtou32(token, 0, &tid_rate->num_rate_code)) {
		return -EINVAL;
	}

	if (tid_rate->num_rate_code > MAX_RATE_CODE_NUM) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("Invalid rate list len %d, the max len is %d"),
		       tid_rate->num_rate_code, MAX_RATE_CODE_NUM);
		return -EINVAL;
	}

	for (i = 0; i < tid_rate->num_rate_code; i++) {
		token = strsep(&sptr, " ");
		if (!token) {
			hddLog(VOS_TRACE_LEVEL_ERROR,
			       FL("not enough rate args (%d), expected :%d"),
			       i, tid_rate->num_rate_code);
			return -EINVAL;
		}
		if (kstrtou32(token, 0, &tid_rate->rate_codes[i])) {
			hddLog(VOS_TRACE_LEVEL_ERROR,
			       FL("rate_codes kstrtou32 fail"));
			return -EINVAL;
		}
	}

send:
	hddLog(VOS_TRACE_LEVEL_ERROR,
	       FL("vdev %d tid %u peer %02x:%02x:%02x:%02x:%02x:%02x"
	       " on_off %u bw %u retry %u rate_num %u"),
	       tid_rate->vdev_id,
	       tid_rate->tid,
	       MAC_ADDR_REF(tid_rate->peer_mac),
	       tid_rate->on_off,
	       tid_rate->bw,
	       tid_rate->retry_count,
	       tid_rate->num_rate_code);

	msg.type = SIR_HAL_PEER_TID_RATE_CUSTOM;
	msg.reserved = 0;
	msg.bodyptr = tid_rate;
	if (VOS_STATUS_SUCCESS !=
	    vos_mq_post_message(VOS_MODULE_ID_WDA, &msg)) {
		vos_mem_free(tid_rate);
		VOS_TRACE(VOS_MODULE_ID_HDD, VOS_TRACE_LEVEL_ERROR,
			  FL("Not able to post PEER_TID_RATE_CUSTOM message to WDA"));
		return -EINVAL;
	}
	else
		hdd_update_tid_rate_peer_table(tid_rate);
	return count;
}

static ssize_t
hdd_sysfs_peer_tid_rate_store(struct device *dev,
			      struct device_attribute *attr,
			      char const *buf, size_t count)
{
	struct net_device *net_dev = container_of(dev, struct net_device, dev);
	ssize_t errno_size;

	vos_ssr_protect(__func__);
	errno_size = __hdd_sysfs_peer_tid_rate_store(net_dev, buf, count);
	vos_ssr_unprotect(__func__);

	return errno_size;
}

static DEVICE_ATTR(peer_tid_rate, 0660,
		       hdd_sysfs_peer_tid_rate_show,
		       hdd_sysfs_peer_tid_rate_store);

int hdd_sysfs_peer_tid_rate_create(struct hdd_adapter_s *adapter)
{
	int error;

	error = device_create_file(&adapter->dev->dev,
				   &dev_attr_peer_tid_rate);
	if (error)
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("could not create tid_rate sysfs file"));

	return error;
}

void hdd_sysfs_peer_tid_rate_destroy(struct hdd_adapter_s *adapter)
{
	device_remove_file(&adapter->dev->dev, &dev_attr_peer_tid_rate);
}
