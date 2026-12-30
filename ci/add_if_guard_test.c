// SPDX-License-Identifier: GPL-2.0-only
/* 由 test_add_if_guard.py 编译。从真实驱动抽取 IPC 初始化和判定函数，用合成帧检查边界。 */
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef EREMOTEIO
#define EREMOTEIO 121
#endif

#if defined(__linux__)
_Static_assert(ETIMEDOUT == 110, "Linux ETIMEDOUT 应为 110");
_Static_assert(EPIPE == 32, "Linux EPIPE 应为 32");
_Static_assert(EIO == 5, "Linux EIO 应为 5");
#endif

typedef uint8_t u8;
typedef uint16_t u16;

struct device {
	int unused;
};

struct usb_interface {
	struct device dev;
};

struct usb_device {
	int unused;
};

struct zt_dev {
	bool alive;
	struct usb_device *udev;
	struct usb_interface *intf;
	int ep_in;
	u8 rx[2048];
	u8 pl[1024];
	u8 mac[6];
	unsigned long last_hb;
};

enum add_if_scenario {
	SC_OK,
	SC_EXTRA,
	SC_SHORT0,
	SC_SHORT1,
	SC_STATUS,
	SC_SEND_ERR,
	SC_STALL_EPIPE,
	SC_TIMEOUT,
};

#define ADD_IF_REQ 0x0006
#define ADD_IF_CFM 0x0007

static bool add_if_guard;
static unsigned long jiffies;
static enum add_if_scenario scenario;
static u16 pending_cfm;
static u16 reply_declared;
static int reply_actual;
static u8 reply_params[16];
static u16 requests[64];
static int sent_count;
static bool stall_active;
static char logs[8192];
static size_t log_len;

static void test_log(char level, const char *fmt, ...)
{
	size_t remain = sizeof(logs) - log_len;
	va_list ap;
	int n;

	if (remain < 3)
		return;
	logs[log_len++] = level;
	logs[log_len++] = ':';
	remain -= 2;
	va_start(ap, fmt);
	n = vsnprintf(logs + log_len, remain, fmt, ap);
	va_end(ap);
	if (n > 0)
		log_len += (size_t)n < remain ? (size_t)n : remain - 1;
}

#define dev_info(dev, fmt, ...) ((void)(dev), test_log('I', fmt, ##__VA_ARGS__))
#define dev_warn(dev, fmt, ...) ((void)(dev), test_log('W', fmt, ##__VA_ARGS__))
#define dev_err(dev, fmt, ...) ((void)(dev), test_log('E', fmt, ##__VA_ARGS__))
#define READ_ONCE(v) (v)
#define min_t(type, a, b) ((type)(a) < (type)(b) ? (type)(a) : (type)(b))
#define msecs_to_jiffies(ms) ((unsigned long)(ms))
#define time_before(a, b) ((long)((a) - (b)) < 0)
#define time_after(a, b) ((long)((b) - (a)) < 0)
#define msleep(ms) ((void)(ms))

static u16 get_unaligned_le16(const u8 *p)
{
	return p[0] | (p[1] << 8);
}

static void put_unaligned_le16(u16 v, u8 *p)
{
	p[0] = v;
	p[1] = v >> 8;
}

static int zt_send(struct zt_dev *z, u16 type, const u8 *payload, u16 hlen);
static void zt_heartbeat(struct zt_dev *z);
static void zt_note_msg(struct zt_dev *z, const u8 *frame, int len);
static void eth_random_addr(u8 *addr);
static int test_bulk_msg(u8 *buf, int n, int *got, int timeout_ms);

#define usb_bulk_msg(dev, pipe, buf, n, sent, ms) \
	test_bulk_msg((buf), (n), (sent), (ms))

#include "add_if_guard.inc"

static u16 cfm_for(u16 id)
{
	switch (id) {
	case 0x0000: return 0x0001;
	case 0x0004: return 0x0005;
	case 0x0102: return 0x0103;
	case 0x010a: return 0x010b;
	case 0x0100: return 0x0101;
	case 0x0002: return 0x0003;
	case 0x0022: return 0x0023;
	case ADD_IF_REQ: return ADD_IF_CFM;
	case 0x0020: return 0x0021;
	case 0x0010: return 0x0011;
	default: return 0;
	}
}

static void arm_add_if_reply(void)
{
	switch (scenario) {
	case SC_OK:
		reply_declared = 2;
		reply_actual = 2;
		reply_params[0] = 0;
		reply_params[1] = 42;
		break;
	case SC_EXTRA:
		reply_declared = 6;
		reply_actual = 6;
		reply_params[0] = 0;
		reply_params[1] = 7;
		reply_params[2] = 0xaa;
		reply_params[3] = 0xbb;
		reply_params[4] = 0xcc;
		reply_params[5] = 0xdd;
		break;
	case SC_SHORT0:
		reply_declared = 2;
		reply_actual = 0;
		break;
	case SC_SHORT1:
		reply_declared = 2;
		reply_actual = 1;
		reply_params[0] = 0;
		break;
	case SC_STATUS:
		reply_declared = 2;
		reply_actual = 2;
		reply_params[0] = 9;
		reply_params[1] = 42;
		break;
	default:
		break;
	}
}

static int zt_send(struct zt_dev *z, u16 type, const u8 *payload, u16 hlen)
{
	u16 id;

	(void)z;
	(void)type;
	(void)hlen;
	id = get_unaligned_le16(payload);
	if (sent_count >= (int)(sizeof(requests) / sizeof(requests[0]))) {
		fprintf(stderr, "FAIL 测试请求过多\n");
		exit(2);
	}
	requests[sent_count++] = id;
	memset(reply_params, 0, sizeof(reply_params));
	reply_declared = 0;
	reply_actual = 0;
	pending_cfm = 0;
	if (scenario == SC_STALL_EPIPE) {
		if (id == ADD_IF_REQ)
			stall_active = true;
		/* 端点停滞后，后续每次 OUT 都在这里失败，不产生成功应答。 */
		if (stall_active)
			return -EPIPE;
	}
	if (id == ADD_IF_REQ) {
		if (scenario == SC_SEND_ERR)
			return -EIO;
		if (scenario == SC_TIMEOUT)
			return 0;
		arm_add_if_reply();
		pending_cfm = ADD_IF_CFM;
		return 0;
	}
	pending_cfm = cfm_for(id);
	if (id == 0x0100) {
		reply_declared = 7;
		reply_actual = 7;
		reply_params[0] = 0;
		reply_params[1] = 0x02;
		reply_params[2] = 0x11;
		reply_params[3] = 0x22;
		reply_params[4] = 0x33;
		reply_params[5] = 0x44;
		reply_params[6] = 0x55;
	}
	return 0;
}

static int test_bulk_msg(u8 *buf, int n, int *got, int timeout_ms)
{
	int i;

	if (!pending_cfm) {
		jiffies += (unsigned long)timeout_ms;
		*got = 0;
		return -ETIMEDOUT;
	}
	if (n < 16 + reply_actual) {
		fprintf(stderr, "FAIL 测试接收缓冲不足\n");
		exit(2);
	}
	memset(buf, 0, (size_t)n);
	memcpy(buf, "WLAN", 4);
	put_unaligned_le16((u16)(8 + reply_declared), buf + 4);
	put_unaligned_le16(T_IPC, buf + 6);
	put_unaligned_le16(pending_cfm, buf + 8);
	put_unaligned_le16(0, buf + 10);
	put_unaligned_le16(100, buf + 12);
	put_unaligned_le16(reply_declared, buf + 14);
	for (i = 0; i < reply_actual; i++)
		buf[16 + i] = reply_params[i];
	*got = 16 + reply_actual;
	pending_cfm = 0;
	return 0;
}

static void zt_heartbeat(struct zt_dev *z) { (void)z; }
static void zt_note_msg(struct zt_dev *z, const u8 *frame, int len)
{ (void)z; (void)frame; (void)len; }
static void eth_random_addr(u8 *addr) { memset(addr, 0xaa, 6); }

struct case_state {
	int rc;
	int sent;
	int last;
	bool has_0020;
	bool has_0010;
};

static struct case_state run_case(bool guard, enum add_if_scenario sc)
{
	struct zt_dev z;
	struct usb_interface intf;
	struct case_state s;
	int i;

	memset(&z, 0, sizeof(z));
	memset(&intf, 0, sizeof(intf));
	z.alive = true;
	z.intf = &intf;
	add_if_guard = guard;
	scenario = sc;
	stall_active = false;
	pending_cfm = 0;
	jiffies = 0;
	sent_count = 0;
	logs[0] = '\0';
	log_len = 0;
	s.rc = zt_run_init(&z);
	s.sent = sent_count;
	s.last = sent_count ? requests[sent_count - 1] : 0;
	s.has_0020 = false;
	s.has_0010 = false;
	for (i = 0; i < sent_count; i++) {
		if (requests[i] == 0x0020)
			s.has_0020 = true;
		if (requests[i] == 0x0010)
			s.has_0010 = true;
	}
	return s;
}

static int checks;
static int failures;

static void check(bool ok, const char *name, const char *detail)
{
	checks++;
	if (ok)
		return;
	failures++;
	fprintf(stderr, "FAIL [%s] %s\n", name, detail);
}

static void expect_rc(const char *name, const struct case_state *s, int want)
{
	char detail[96];

	snprintf(detail, sizeof(detail), "期望返回 %d，实际 %d", want, s->rc);
	check(s->rc == want, name, detail);
}

static void expect_log(const char *name, const char *needle)
{
	char detail[192];

	snprintf(detail, sizeof(detail), "日志缺少：%s", needle);
	check(strstr(logs, needle) != NULL, name, detail);
}

static void expect_no_log(const char *name, const char *needle)
{
	char detail[192];

	snprintf(detail, sizeof(detail), "日志不应包含：%s", needle);
	check(strstr(logs, needle) == NULL, name, detail);
}

/* 日志校验保留完整字符串，只按当前平台 errno 生成错误码文本。 */
static void expect_zt_cmd_failed(const char *name, int err)
{
	char expected[96];

	snprintf(expected, sizeof(expected), "E:MM_ADD_IF: zt_cmd failed: %d", err);
	expect_log(name, expected);
}

static void expect_no_zt_cmd_failed(const char *name, int err)
{
	char forbidden[96];

	snprintf(forbidden, sizeof(forbidden), "zt_cmd failed: %d", err);
	expect_no_log(name, forbidden);
}

static void expect_log_order(const char *name, const char *first, const char *second)
{
	const char *a = strstr(logs, first);
	const char *b = strstr(logs, second);

	check(a && b && a < b, name, "两段原日志缺失或顺序不符");
}

static void expect_requests(const char *name, const u16 *want, int count)
{
	char detail[160];
	int i;

	if (sent_count != count) {
		snprintf(detail, sizeof(detail), "期望 %d 个请求，实际 %d 个",
			 count, sent_count);
		check(false, name, detail);
		return;
	}
	for (i = 0; i < count; i++) {
		if (requests[i] != want[i]) {
			snprintf(detail, sizeof(detail), "请求 #%d 期望 0x%04x，实际 0x%04x",
				 i, (unsigned int)want[i], (unsigned int)requests[i]);
			check(false, name, detail);
			return;
		}
	}
	check(true, name, "请求顺序一致");
}

static void expect_stopped(const char *name, const struct case_state *s)
{
	check(s->sent > 0 && s->last == ADD_IF_REQ, name,
	      "最后一个请求应为 MM_ADD_IF_REQ (0x0006)");
	check(!s->has_0020, name, "失败后不应发送 0x0020");
	check(!s->has_0010, name, "失败后不应发送 0x0010");
	expect_no_log(name, "=== init done, firmware running ===");
}

static void expect_continued(const char *name, const struct case_state *s)
{
	expect_rc(name, s, 0);
	check(s->has_0020, name, "成功或关闭守卫后应发送 0x0020");
	check(s->has_0010, name, "成功或关闭守卫后应发送 0x0010");
	expect_log(name, "=== init done, firmware running ===");
}

int main(void)
{
	struct case_state s;
	static const u16 stalled_tail[] = {
		0x0000, 0x0004, 0x0102, 0x010a, 0x0112, 0x0100, 0x0002,
		0x050e, 0x050e, 0x050e, 0x050e, 0x0022, 0x0006, 0x0020, 0x0010,
	};
	static const u16 stalled_stop[] = {
		0x0000, 0x0004, 0x0102, 0x010a, 0x0112, 0x0100, 0x0002,
		0x050e, 0x050e, 0x050e, 0x050e, 0x0022, 0x0006,
	};

	/* 关闭守卫：原有成功、短应答、非零状态与超时告警都原样继续。 */
	s = run_case(false, SC_OK);
	expect_continued("off_ok", &s);
	expect_log("off_ok", "I:MM_ADD_IF_CFM: status=0 inst_nbr=42");
	s = run_case(false, SC_SHORT0);
	expect_continued("off_short", &s);
	expect_log("off_short", "W:MM_ADD_IF 无 CFM");
	expect_no_log("off_short", "params len=");
	s = run_case(false, SC_STATUS);
	expect_continued("off_status", &s);
	expect_log("off_status", "I:MM_ADD_IF_CFM: status=9 inst_nbr=42");
	s = run_case(false, SC_TIMEOUT);
	expect_continued("off_timeout", &s);
	expect_log("off_timeout", "W:timeout waiting for cfm 0x0007");
	expect_log("off_timeout", "W:MM_ADD_IF 无 CFM");

	/* 开启守卫：成功含非零实例号与尾随字段，仍沿用原日志并完成初始化。 */
	s = run_case(true, SC_OK);
	expect_continued("on_ok", &s);
	expect_log("on_ok", "I:MM_ADD_IF_CFM: status=0 inst_nbr=42");
	s = run_case(true, SC_EXTRA);
	expect_continued("on_extra", &s);
	expect_log("on_extra", "I:MM_ADD_IF_CFM: status=0 inst_nbr=7");

	/* 开启守卫：有效参数不足 2 字节；0 字节时上一应答仍留在 resp 中。 */
	s = run_case(true, SC_SHORT0);
	expect_rc("on_short0", &s, -EPROTO);
	expect_log("on_short0", "E:MM_ADD_IF_CFM: params len=0 (< 2)");
	expect_stopped("on_short0", &s);
	s = run_case(true, SC_SHORT1);
	expect_rc("on_short1", &s, -EPROTO);
	expect_log("on_short1", "E:MM_ADD_IF_CFM: params len=1 (< 2)");
	expect_stopped("on_short1", &s);

	/* 开启守卫：足够参数但 status 非零。 */
	s = run_case(true, SC_STATUS);
	expect_rc("on_status", &s, -EREMOTEIO);
	expect_log("on_status", "E:MM_ADD_IF_CFM: rejected, status=9 inst_nbr=42");
	expect_stopped("on_status", &s);

	/* 开启守卫：zt_cmd 的发送错误与等待超时原样传播。 */
	s = run_case(true, SC_SEND_ERR);
	expect_rc("on_send_err", &s, -EIO);
	expect_zt_cmd_failed("on_send_err", -EIO);
	expect_stopped("on_send_err", &s);
	s = run_case(true, SC_TIMEOUT);
	expect_rc("on_timeout", &s, -ETIMEDOUT);
	expect_zt_cmd_failed("on_timeout", -ETIMEDOUT);
	expect_stopped("on_timeout", &s);

	/* OUT STALL：从 MM_ADD_IF_REQ 起每次 OUT 都返回 -EPIPE，旧路径仍继续。 */
	s = run_case(false, SC_STALL_EPIPE);
	expect_continued("stall_off", &s);
	expect_log("stall_off", "W:MM_ADD_IF 无 CFM");
	expect_log_order("stall_off", "W:MM_ADD_IF 无 CFM",
			 "I:=== init done, firmware running ===");
	expect_no_log("stall_off", "MM_ADD_IF: zt_cmd failed:");
	expect_requests("stall_off", stalled_tail,
			(int)(sizeof(stalled_tail) / sizeof(stalled_tail[0])));
	s = run_case(true, SC_STALL_EPIPE);
	expect_rc("stall_on", &s, -EPIPE);
	expect_zt_cmd_failed("stall_on", -EPIPE);
	expect_no_log("stall_on", "MM_ADD_IF 无 CFM");
	expect_no_log("stall_on", "MM_ADD_IF_CFM: status=");
	expect_no_zt_cmd_failed("stall_on", -EIO);
	expect_stopped("stall_on", &s);
	expect_requests("stall_on", stalled_stop,
			(int)(sizeof(stalled_stop) / sizeof(stalled_stop[0])));
	/* 普通 -EIO 场景仍应走各自的错误码，不与 STALL 混用。 */
	s = run_case(true, SC_SEND_ERR);
	expect_rc("eio_after_stall", &s, -EIO);
	expect_zt_cmd_failed("eio_after_stall", -EIO);
	expect_no_zt_cmd_failed("eio_after_stall", -EPIPE);

	if (failures) {
		fprintf(stderr, "add_if_guard: %d 项失败，%d 项通过\n",
			failures, checks - failures);
		return 1;
	}
	printf("add_if_guard OK: %d 项通过\n", checks);
	return 0;
}
