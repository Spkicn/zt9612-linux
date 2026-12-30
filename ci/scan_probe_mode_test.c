// SPDX-License-Identifier: GPL-2.0-only
/* 小型公开夹具：真实策略函数与 hw_scan 回调只依赖这里的内核接口桩。 */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define READ_ONCE(x) (*(const volatile __typeof__(x) *)&(x))
#define WRITE_ONCE(x, val) (*(volatile __typeof__(x) *)&(x) = (val))
#define ZT_MAX_SCAN_CH 8

enum {
	IEEE80211_CHAN_NO_IR = 0x01,
	IEEE80211_CHAN_RADAR = 0x02,
};

struct cfg80211_ssid {
	u8 ssid[32];
	u8 ssid_len;
};

struct ieee80211_channel {
	unsigned int flags;
	u16 center_freq;
};

struct cfg80211_scan_request {
	struct cfg80211_ssid *ssids;
	int n_ssids;
	int n_channels;
	struct ieee80211_channel *channels[ZT_MAX_SCAN_CH];
};

struct ieee80211_scan_request {
	struct cfg80211_scan_request req;
};

struct wiphy {
	int unused;
};

struct ieee80211_vif {
	struct {
		bool assoc;
	} cfg;
};

struct ieee80211_hw {
	struct wiphy *wiphy;
	void *priv;
	struct {
		struct {
			struct ieee80211_channel *chan;
		} chandef;
	} conf;
};

struct mutex {
	bool locked;
};

struct work_struct {
	int unused;
};

struct zt_dev {
	struct mutex lock;
	struct work_struct scan_work;
	bool scan_running;
	u16 scan_freqs[ZT_MAX_SCAN_CH];
	int scan_nfreqs;
	u16 scan_home_freq;
	bool scan_require_cfm;
	bool scan_aborted;
	u8 scan_probe_mode;
};

static int scan_probe;
static bool scan_restore;
static int scheduled;

static void mutex_lock(struct mutex *lock)
{
	lock->locked = true;
}

static void mutex_unlock(struct mutex *lock)
{
	lock->locked = false;
}

static bool schedule_work(struct work_struct *work)
{
	(void)work;
	scheduled++;
	return true;
}

static struct zt_dev *zt_from_hw(struct ieee80211_hw *hw)
{
	return hw->priv;
}

#include "scan_probe_mode.inc"

static int checks;
static int failures;

static void expect_int(const char *name, long want, long got)
{
	checks++;
	if (want == got)
		return;
	failures++;
	fprintf(stderr, "FAIL [%s] 期望 %ld，实际 %ld\n", name, want, got);
}

static void init_request(struct cfg80211_scan_request *req, int n_ssids,
			 int n_channels)
{
	static struct cfg80211_ssid wildcard;
	static struct ieee80211_channel channel = { .center_freq = 2412 };
	int i;

	memset(req, 0, sizeof(*req));
	req->n_ssids = n_ssids;
	req->n_channels = n_channels;
	if (n_ssids)
		req->ssids = &wildcard;
	for (i = 0; i < n_channels; i++)
		req->channels[i] = &channel;
}

static int submit(struct zt_dev *z, struct ieee80211_hw *hw,
		  struct ieee80211_scan_request *hr, int mode,
		  int n_ssids, int n_channels)
{
	struct ieee80211_vif vif = { 0 };

	memset(z, 0, sizeof(*z));
	memset(hw, 0, sizeof(*hw));
	hw->priv = z;
	scheduled = 0;
	scan_probe = mode;
	init_request(&hr->req, n_ssids, n_channels);
	return zt_mac_hw_scan(hw, &vif, hr);
}

int main(void)
{
	static const int modes[] = { -1, 0, 1, 2, 3 };
	struct zt_dev z;
	struct ieee80211_hw hw;
	struct ieee80211_scan_request hr;
	struct ieee80211_vif vif = { 0 };
	struct ieee80211_channel channel = { .center_freq = 5745 };
	char name[96];
	size_t i;
	int rc;

	for (i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
		scan_probe = modes[i];
		init_request(&hr.req, 0, 1);
		snprintf(name, sizeof(name), "request_mode.passive.%d", modes[i]);
		expect_int(name, 0, zt_scan_probe_request_mode(&hr.req));
		init_request(&hr.req, 1, 1);
		snprintf(name, sizeof(name), "request_mode.active.%d", modes[i]);
		expect_int(name, modes[i] == 1 || modes[i] == 2 ? modes[i] : 0,
			   zt_scan_probe_request_mode(&hr.req));
	}
	for (i = 0; i < 3; i++) {
		rc = submit(&z, &hw, &hr, modes[i + 1], 0, 1);
		snprintf(name, sizeof(name), "hw_scan.passive.%d.rc", modes[i + 1]);
		expect_int(name, 0, rc);
		snprintf(name, sizeof(name), "hw_scan.passive.%d.mode", modes[i + 1]);
		expect_int(name, 0, z.scan_probe_mode);
		expect_int("hw_scan.passive.scheduled", 1, scheduled);
		expect_int("hw_scan.passive.lock_released", 0, z.lock.locked);

		rc = submit(&z, &hw, &hr, modes[i + 1], 1, 1);
		snprintf(name, sizeof(name), "hw_scan.active.%d.rc", modes[i + 1]);
		expect_int(name, 0, rc);
		snprintf(name, sizeof(name), "hw_scan.active.%d.mode", modes[i + 1]);
		expect_int(name, modes[i + 1], z.scan_probe_mode);
		expect_int("hw_scan.active.running", 1, z.scan_running);
		expect_int("hw_scan.active.scheduled", 1, scheduled);
		expect_int("hw_scan.active.lock_released", 0, z.lock.locked);
		scan_probe = 0;
		expect_int("hw_scan.active.snapshot_kept", modes[i + 1],
			   z.scan_probe_mode);
	}
	rc = submit(&z, &hw, &hr, 3, 1, 1);
	expect_int("hw_scan.invalid_mode.rc", 0, rc);
	expect_int("hw_scan.invalid_mode.snapshot", 0, z.scan_probe_mode);
	rc = submit(&z, &hw, &hr, 1, 1, 0);
	expect_int("hw_scan.empty.rc", -EINVAL, rc);
	expect_int("hw_scan.empty.snapshot", 0, z.scan_probe_mode);
	expect_int("hw_scan.empty.running", 0, z.scan_running);
	expect_int("hw_scan.empty.scheduled", 0, scheduled);
	rc = submit(&z, &hw, &hr, 1, 1, 1);
	expect_int("hw_scan.busy.setup_rc", 0, rc);
	scan_probe = 2;
	rc = zt_mac_hw_scan(&hw, &vif, &hr);
	expect_int("hw_scan.busy.rc", -EBUSY, rc);
	expect_int("hw_scan.busy.snapshot_kept", 1, z.scan_probe_mode);
	expect_int("hw_scan.busy.running_kept", 1, z.scan_running);
	expect_int("hw_scan.busy.scheduled_kept", 1, scheduled);
	expect_int("channel.allowed", 1, zt_scan_probe_channel_ok(&channel));
	channel.flags = IEEE80211_CHAN_NO_IR;
	expect_int("channel.no_ir", 0, zt_scan_probe_channel_ok(&channel));
	channel.flags = IEEE80211_CHAN_RADAR;
	expect_int("channel.radar", 0, zt_scan_probe_channel_ok(&channel));
	expect_int("channel.unknown", 0, zt_scan_probe_channel_ok(NULL));

	/* 拒绝新请求不能改写在途状态，下一次接收则要重算。 */
	init_request(&hr.req, 1, 1);
	z.scan_running = false;
	hw.conf.chandef.chan = &channel;
	vif.cfg.assoc = true;
	scan_restore = true;
	rc = zt_mac_hw_scan(&hw, &vif, &hr);
	expect_int("restore.associated.rc", 0, rc);
	expect_int("restore.associated.home", 5745, z.scan_home_freq);
	expect_int("restore.associated.require_cfm", 1, z.scan_require_cfm);
	vif.cfg.assoc = false;
	rc = zt_mac_hw_scan(&hw, &vif, &hr);
	expect_int("restore.busy.rc", -EBUSY, rc);
	expect_int("restore.busy.home_kept", 5745, z.scan_home_freq);
	expect_int("restore.busy.require_cfm_kept", 1, z.scan_require_cfm);
	z.scan_running = false;
	rc = zt_mac_hw_scan(&hw, &vif, &hr);
	expect_int("restore.unassociated.rc", 0, rc);
	expect_int("restore.unassociated.home", 0, z.scan_home_freq);
	expect_int("restore.unassociated.require_cfm", 0, z.scan_require_cfm);
	z.scan_running = false;
	vif.cfg.assoc = true;
	hw.conf.chandef.chan = NULL;
	rc = zt_mac_hw_scan(&hw, &vif, &hr);
	expect_int("restore.no_channel.rc", 0, rc);
	expect_int("restore.no_channel.require_cfm", 0, z.scan_require_cfm);
	z.scan_running = false;
	hw.conf.chandef.chan = &channel;
	scan_restore = false;
	rc = zt_mac_hw_scan(&hw, &vif, &hr);
	expect_int("restore.disabled.rc", 0, rc);
	expect_int("restore.disabled.home", 0, z.scan_home_freq);
	expect_int("restore.disabled.require_cfm", 0, z.scan_require_cfm);

	if (failures) {
		fprintf(stderr, "scan_probe_mode FAIL: %d 项失败，%d 项通过\n",
			failures, checks - failures);
		return 1;
	}
	printf("scan_probe_mode OK: %d 项通过\n", checks);
	return 0;
}
