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
 * DOC: wlan_hdd_sysfs_ack_rate.c
 *
 * WLAN Host Device Driver implementation to create sysfs ack_rate
 */

#include <wlan_hdd_sysfs_ack_rate.h>
#include <wma.h>
#include <wlan_hdd_sysfs.h>

uint32_t ack_rate_config = ACK_RATE_DEFAULT; /* defalut setting */
static DEFINE_MUTEX(ack_rate_config_mutex);

bool hdd_is_valid_ack_rate(uint32_t rate) {
	switch (rate) {
	case ACK_6MBPS_OFDM:
	case ACK_RATE_DEFAULT:
		return true;
	default:
		return false;
	}
}

void hdd_reset_ack_rate_config(void)
{
	mutex_lock(&ack_rate_config_mutex);
	ack_rate_config = ACK_RATE_DEFAULT;
	mutex_unlock(&ack_rate_config_mutex);
}

static ssize_t
__hdd_sysfs_ack_rate_show(struct net_device *net_dev, char *buf)
{
	int ret = 0;

	/* ACK RATE CODE:
	 * - ACK_6MBPS_OFDM (0x003):   6Mbps OFDM ACK rate
	 * - ACK_12MBPS_OFDM (0x002):  12Mbps OFDM ACK rate
	 * - ACK_24MBPS_OFDM (0x001):  24Mbps OFDM ACK rate
	 * - ACK_RATE_DEFAULT (0xFFFF): Restore defalut rates
	 */
	mutex_lock(&ack_rate_config_mutex);
	ret = scnprintf(buf, PAGE_SIZE, "%d\n", ack_rate_config);
	mutex_unlock(&ack_rate_config_mutex);

	return ret;
}

static ssize_t
hdd_sysfs_ack_rate_show(struct device *dev,
			struct device_attribute *attr,
			char *buf)
{
	struct net_device *net_dev = container_of(dev, struct net_device, dev);
	ssize_t err_size;

	vos_ssr_protect(__func__);
	err_size = __hdd_sysfs_ack_rate_show(net_dev, buf);
	vos_ssr_unprotect(__func__);

	return err_size;
}

static ssize_t
__hdd_sysfs_ack_rate_store(struct net_device *net_dev,
			   char const *buf, size_t count)
{
	char buf_local[MAX_SYSFS_USER_COMMAND_SIZE_LENGTH + 1];
	char *sptr, *token;
	struct hdd_adapter_s *adapter;
	tHalHandle hHal;
	int ret;
	uint32_t ack_rate;
	eHalStatus status;

	adapter = (hdd_adapter_t *) netdev_priv(net_dev);
	if (!adapter || adapter->magic != WLAN_HDD_ADAPTER_MAGIC)
		return -EINVAL;

	hHal = WLAN_HDD_GET_HAL_CTX(adapter);

	ret = hdd_sysfs_validate_and_copy_buf(buf_local, sizeof(buf_local),
					      buf, count);

	if (ret) {
		hddLog(VOS_TRACE_LEVEL_ERROR, FL("invalid input"));
		return ret;
	}

	hddLog(VOS_TRACE_LEVEL_DEBUG,
	       FL("ack_rate: count %zu buf_local:(%s) net_devname %s"),
	       count, buf_local, net_dev->name);

	sptr = buf_local;
	/* Get ack_rate value */
	token = strsep(&sptr, " ");
	if (!token) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("Get ack rate fail"));
		return -EINVAL;
	}
	if (kstrtou32(token, 0, &ack_rate)) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("ack rate kstrtou32 fail"));
		return -EINVAL;
	}
	if (!hdd_is_valid_ack_rate(ack_rate)) {
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("ack rate %x is invalid"), ack_rate);
		return -EINVAL;
	}

	hddLog(VOS_TRACE_LEVEL_INFO, FL("vdev %d ack_rate=%d"),
	       adapter->sessionId, ack_rate);

	status = sme_set_ack_rate(hHal, adapter->sessionId, ack_rate);
	if (status == eHAL_STATUS_SUCCESS) {
		mutex_lock(&ack_rate_config_mutex);
		ack_rate_config = ack_rate;
		mutex_unlock(&ack_rate_config_mutex);
	}

	return count;
}

static ssize_t
hdd_sysfs_ack_rate_store(struct device *dev,
			 struct device_attribute *attr,
			 char const *buf, size_t count)
{
	struct net_device *net_dev = container_of(dev, struct net_device, dev);
	ssize_t errno_size;

	vos_ssr_protect(__func__);
	errno_size = __hdd_sysfs_ack_rate_store(net_dev, buf, count);
	vos_ssr_unprotect(__func__);

	return errno_size;
}

static DEVICE_ATTR(ack_rate, 0660,
		   hdd_sysfs_ack_rate_show,
		   hdd_sysfs_ack_rate_store);

int hdd_sysfs_ack_rate_create(struct hdd_adapter_s *adapter)
{
	int error;

	error = device_create_file(&adapter->dev->dev,
				   &dev_attr_ack_rate);
	if (error)
		hddLog(VOS_TRACE_LEVEL_ERROR,
		       FL("could not create ack_rate sysfs file"));

	return error;
}

void hdd_sysfs_ack_rate_destroy(struct hdd_adapter_s *adapter)
{
	device_remove_file(&adapter->dev->dev, &dev_attr_ack_rate);
}
