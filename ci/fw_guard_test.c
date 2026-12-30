// SPDX-License-Identifier: GPL-2.0-only
/* 由 test_fw_guard.py 编译。用合成的一段主固件和一段配置检查发包边界。 */
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef EREMOTEIO
#define EREMOTEIO 121
#endif

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

struct zt_dev {
	bool alive;
	u8 tx[1024], rx[2048], pl[1024];
};

struct firmware {
	const u8 *data;
	size_t size;
};

static u8 image[28 + 219048], settings[212];
static struct firmware blobs[] = {{image, sizeof(image)}, {settings, sizeof(settings)}};
static bool fw_guard;
static unsigned long jiffies;
static int sent_count, reads, last_sub, fault, fail_at;
static u32 last_addr;

enum {
	OK, BAD_HELLO, SHORT_HELLO, WRONG_ADDR, BAD_STATUS, SHORT_OUT, TIMEOUT_OUT,
	NO_READY, NO_NOTIFY, FOREIGN_NOTIFY, BAD_LENGTH, SHORT_ACK, OTHER_FIRST,
	PADDED, WRONG_READY, RETRY_HELLO, NO_ACK, WRONG_NOTIFY_LENGTH, NOTIFY_PARAMS
};

#define READ_ONCE(v) (v)
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define msecs_to_jiffies(ms) (ms)
#define time_before(a, b) ((a) < (b))
#define msleep(ms) (jiffies += (ms))
#define dev_info(...)
#define dev_warn(...)
#define dev_err(...)
#define request_firmware(out, name, dev) fake_file(out, name)
#define release_firmware(fw) ((void)(fw))
#define usb_bulk_msg(dev, pipe, buf, n, sent, ms) send_packet(buf, n, sent)

static int fake_file(const struct firmware **out, const char *name)
{
	*out = &blobs[!strcmp(name, "zt9612_settings.bin")];
	return 0;
}

static u16 get_unaligned_le16(const u8 *p)
{
	return p[0] | (p[1] << 8);
}

static u32 get_unaligned_le32(const u8 *p)
{
	return get_unaligned_le16(p) | ((u32)get_unaligned_le16(p + 2) << 16);
}

static void put_unaligned_le16(u16 v, u8 *p)
{
	p[0] = v;
	p[1] = v >> 8;
}

static void put_unaligned_le32(u32 v, u8 *p)
{
	put_unaligned_le16(v, p);
	put_unaligned_le16(v >> 16, p + 2);
}

static int send_packet(const u8 *buf, int n, int *sent);
static int zt_recv(struct zt_dev *z, u16 *type, int *len, int timeout);
#include "m1.inc"

static int send_packet(const u8 *buf, int n, int *sent)
{
	assert(n == 8 + get_unaligned_le16(buf + 4));
	assert(!memcmp(buf, "WLAN", 4));
	sent_count++;
	last_sub = buf[8];
	if (last_sub == SUB_FW_LAST)
		last_addr = get_unaligned_le32(buf + 9);
	*sent = n;
	if (sent_count == fail_at) {
		if (fault == SHORT_OUT)
			*sent = n - 1;
		if (fault == TIMEOUT_OUT)
			return -ETIMEDOUT;
	}
	return 0;
}

static int zt_recv(struct zt_dev *z, u16 *type, int *len, int timeout)
{
	const u8 hello[] = {1, 0, 1, 0, 0, 0, 9, 0};
	const u8 bad[] = {1, 1, 0, 0, 0, 4, 0};
	u8 *p = z->rx + 8;

	jiffies += timeout;
	reads++;
	memset(z->rx, 0, sizeof(z->rx));
	*type = T_FW_WRITE;
	*len = 16;
	if (last_sub == SUB_FW_START) {
		if (fault == NO_READY || (fault == RETRY_HELLO && sent_count == 1))
			return -ETIMEDOUT;
		if (fault == OTHER_FIRST && reads == 1)
			*type = T_IPC;
		memcpy(p, hello, sizeof(hello));
		if (fault == WRONG_READY)
			p[6] ^= 1;
		if (fault == BAD_HELLO) {
			memcpy(p, bad, sizeof(bad));
			*len = 15;
		}
		if (fault == SHORT_HELLO)
			*len = 9;
	} else if (last_sub == SUB_FW_LAST) {
		*len = 15;
		p[0] = SUB_FW_ACK;
		put_unaligned_le32(last_addr, p + 1);
		if (sent_count == fail_at) {
			if (fault == NO_ACK)
				return -ETIMEDOUT;
			if (fault == WRONG_ADDR)
				p[1] ^= 1;
			if (fault == BAD_STATUS)
				p[5] = 1;
			if (fault == SHORT_ACK)
				*len = 13;
		}
	} else {
		assert(last_sub == SUB_RUN);
		if (fault == NO_NOTIFY)
			return -ETIMEDOUT;
		*type = T_IPC;
		put_unaligned_le16(fault == FOREIGN_NOTIFY ? 5 : 0x0200, p);
		if (fault == NOTIFY_PARAMS)
			put_unaligned_le16(1, p + 6);
		if (fault == WRONG_NOTIFY_LENGTH)
			*len = 17;
	}
	put_unaligned_le16(fault == BAD_LENGTH ? 100 : *len - 8, z->rx + 4);
	if (fault == PADDED)
		*len += 16;
	return 0;
}

static void check(bool guard, int mode, int at, int rc, int count)
{
	struct zt_dev z = {.alive = true};

	fw_guard = guard;
	jiffies = sent_count = reads = 0;
	fault = mode;
	fail_at = at;
	assert(zt_boot(&z) == rc);
	assert(sent_count == count);
	if (!rc)
		assert(last_sub == SUB_RUN);
}

int main(void)
{
	put_unaligned_le16(ZT_MAGIC, image);
	image[8] = 1;
	put_unaligned_le32(0x61070000, image + 16);
	put_unaligned_le32(sizeof(image) - 28, image + 20);
	put_unaligned_le32(28, image + 24);

	/* 握手、449 块主固件、配置、运行，共 452 次写入。 */
	check(false, OK, 0, 0, 452);
	check(true, OK, 0, 0, 452);
	check(true, OTHER_FIRST, 0, 0, 452);
	check(true, PADDED, 0, 0, 452);
	check(true, RETRY_HELLO, 0, 0, 453);
	check(true, WRONG_READY, 0, -EPROTO, 1);
	check(false, SHORT_OUT, 2, 0, 452);
	check(false, TIMEOUT_OUT, 2, -ETIMEDOUT, 2);
	check(false, BAD_HELLO, 0, 0, 452);
	check(false, BAD_STATUS, 450, 0, 452);
	check(false, NO_NOTIFY, 0, 0, 452);
	check(true, NO_READY, 0, -ETIMEDOUT, 3);
	check(true, BAD_HELLO, 0, -EPROTO, 1);
	check(true, SHORT_HELLO, 0, -EPROTO, 1);
	check(true, BAD_LENGTH, 0, -EPROTO, 1);
	for (int i = 450; i <= 451; i++) {
		check(true, NO_ACK, i, -ETIMEDOUT, i);
		check(true, WRONG_ADDR, i, -EPROTO, i);
		check(true, SHORT_ACK, i, -EPROTO, i);
		check(true, BAD_STATUS, i, -EIO, i);
	}
	for (int i = 1; i <= 452; i++) {
		check(true, SHORT_OUT, i, -EREMOTEIO, i);
		check(true, TIMEOUT_OUT, i, -ETIMEDOUT, i);
	}
	check(true, NO_NOTIFY, 0, -ETIMEDOUT, 452);
	check(true, FOREIGN_NOTIFY, 0, -ETIMEDOUT, 452);
	check(true, WRONG_NOTIFY_LENGTH, 0, -ETIMEDOUT, 452);
	check(true, NOTIFY_PARAMS, 0, -ETIMEDOUT, 452);
	puts("M1 OK");
	return 0;
}
