// SPDX-License-Identifier: MIT
/*
 * Init for the dwc2 suspend test on QEMU raspi3b: reads the USB disk with
 * O_DIRECT, runs s2idle with pm_test=devices once as booted, then three
 * times (console_suspend Y, Y, N) with wakeup off on the controller, so that
 * dwc2_suspend() powers the hardware down, checking after each resume that
 * the disk reads back the same; then prints the function trace of the dwc2
 * suspend helpers.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <unistd.h>

static int put(const char *path, const char *val)
{
	int fd = open(path, O_WRONLY), ret, err;

	if (fd < 0) {
		printf("open %s: %s\n", path, strerror(errno));
		return -1;
	}
	ret = write(fd, val, strlen(val));
	err = errno;
	close(fd);
	if (ret != (int)strlen(val)) {
		printf("write %s to %s: %s\n", val, path,
		       ret < 0 ? strerror(err) : "short write");
		return -1;
	}
	return 0;
}

static const char *const traced[] = {
	"dwc2_suspend", "dwc2_resume", "dwc2_disable_global_interrupts",
	"dwc2_enable_global_interrupts", "__dwc2_lowlevel_hw_disable",
	"__dwc2_lowlevel_hw_enable", "dwc2_host_can_poweroff_phy",
	"dwc2_restore_critical_registers",
};

static void cat(const char *path, const char *match)
{
	char line[512];
	FILE *f = fopen(path, "r");

	if (!f)
		return;
	while (fgets(line, sizeof(line), f))
		if (!match || strstr(line, match))
			fputs(line, stdout);
	fclose(f);
}

/* FNV-1a over the first 4 MiB of the disk, read past the page cache */
static int disk_sum(uint64_t *sum)
{
	size_t len = 1 << 20;
	uint64_t h = 1469598103934665603ULL;
	void *buf;
	int fd, i;

	if (posix_memalign(&buf, 4096, len))
		return -1;
	fd = open("/dev/sda", O_RDONLY | O_DIRECT);
	if (fd < 0) {
		free(buf);
		return -1;
	}
	for (i = 0; i < 4; i++) {
		ssize_t n = read(fd, buf, len), j;

		if (n != (ssize_t)len) {
			close(fd);
			free(buf);
			return -1;
		}
		for (j = 0; j < n; j++)
			h = (h ^ ((unsigned char *)buf)[j]) * 1099511628211ULL;
	}
	close(fd);
	free(buf);
	*sum = h;
	return 0;
}

/* power/wakeup of the controller and of every USB device */
static void show_wakeup(void)
{
	static const char *const paths[] = {
		"/sys/bus/platform/devices/3f980000.usb/power/wakeup",
		"/sys/bus/usb/devices/usb1/power/wakeup",
		"/sys/bus/usb/devices/1-1/power/wakeup",
		"/sys/bus/usb/devices/1-1.1/power/wakeup",
	};
	char buf[32];
	unsigned int i;

	for (i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
		int fd = open(paths[i], O_RDONLY), n;

		if (fd < 0)
			continue;
		n = read(fd, buf, sizeof(buf) - 1);
		close(fd);
		buf[n > 0 ? n : 0] = 0;
		printf("  %s: %s", paths[i], buf);
	}
}

int main(void)
{
	static const char *const modes[] = { "Y", "Y", "Y", "N" };
	uint64_t want, got;
	unsigned int i;
	int fd, bad = 0;

	mount("proc", "/proc", "proc", 0, NULL);
	mount("sysfs", "/sys", "sysfs", 0, NULL);
	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
	mount("tracefs", "/sys/kernel/tracing", "tracefs", 0, NULL);
	fd = open("/dev/console", O_RDWR);
	if (fd >= 0) {
		dup2(fd, 1);
		dup2(fd, 2);
	}
	setvbuf(stdout, NULL, _IONBF, 0);

	printf("DWC2-TEST start\n");
	for (i = 0; i < 60 && access("/dev/sda", F_OK); i++)
		sleep(1);
	if (disk_sum(&want)) {
		printf("DWC2-TEST no USB disk\n");
		cat("/proc/interrupts", NULL);
		goto out;
	}
	printf("DWC2-TEST disk sum %016llx\n", (unsigned long long)want);

	/* ftrace takes one function per write; these append */
	for (i = 0; i < sizeof(traced) / sizeof(traced[0]); i++)
		if (put("/sys/kernel/tracing/set_ftrace_filter", traced[i]))
			printf("DWC2-TEST %s is not traceable\n", traced[i]);
	printf("DWC2-TEST traced functions:\n");
	cat("/sys/kernel/tracing/set_ftrace_filter", NULL);
	printf("DWC2-TEST wakeup settings:\n");
	show_wakeup();
	put("/sys/kernel/tracing/current_tracer", "function");
	put("/sys/power/pm_print_times", "1");
	put("/sys/power/pm_test", "devices");
	for (i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
		int ret;

		/* After the first run, make dwc2_suspend() power down */
		if (i == 1) {
			put("/sys/bus/platform/devices/3f980000.usb/power/wakeup",
			    "disabled");
			printf("DWC2-TEST controller wakeup now disabled\n");
		}

		put("/sys/module/printk/parameters/console_suspend", modes[i]);
		printf("DWC2-TEST %u console_suspend=%s: suspending\n", i, modes[i]);
		ret = put("/sys/power/state", "mem");
		sleep(3);
		if (disk_sum(&got) || got != want)
			bad = 1;
		printf("DWC2-TEST %u console_suspend=%s: back %s, disk %s\n", i,
		       modes[i], ret ? "with an error" : "ok",
		       got == want ? "reads the same" : "BAD");
	}
	printf("DWC2-TEST trace\n");
	cat("/sys/kernel/tracing/trace", "dwc2");
	cat("/proc/interrupts", "dwc2");
	printf("DWC2-TEST %s\n", bad ? "FAILED" : "PASSED");
out:
	printf("DWC2-TEST done\n");
	sync();
	reboot(RB_POWER_OFF);
	return 0;
}
