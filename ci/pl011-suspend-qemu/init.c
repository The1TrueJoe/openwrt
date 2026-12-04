// SPDX-License-Identifier: MIT
/*
 * Init for the PL011 suspend test: keeps ttyAMA0 open, as a login shell on
 * the serial console would, then runs s2idle with pm_test=devices once with
 * console_suspend=N and twice with Y, and powers off.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <unistd.h>

static int put(const char *path, const char *val)
{
	int fd = open(path, O_WRONLY);
	int ret, err;

	if (fd < 0) {
		printf("open %s: %s\n", path, strerror(errno));
		return -1;
	}
	ret = write(fd, val, strlen(val));
	err = errno;
	close(fd);
	if (ret < 0) {
		printf("write %s to %s: %s\n", val, path, strerror(err));
		return -1;
	}
	return 0;
}

int main(void)
{
	static const char *const modes[] = { "N", "Y", "Y" };
	unsigned int i;
	int fd;

	mount("proc", "/proc", "proc", 0, NULL);
	mount("sysfs", "/sys", "sysfs", 0, NULL);
	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);

	fd = open("/dev/ttyAMA0", O_RDWR);
	if (fd >= 0) {
		setsid();
		dup2(fd, 0);
		dup2(fd, 1);
		dup2(fd, 2);
	}
	setvbuf(stdout, NULL, _IONBF, 0);

	printf("PL011-TEST start\n");
	put("/sys/power/pm_print_times", "1");
	put("/proc/sys/kernel/softlockup_all_cpu_backtrace", "1");
	put("/sys/power/pm_test", "devices");
	for (i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
		put("/sys/module/printk/parameters/console_suspend", modes[i]);
		printf("PL011-TEST %u console_suspend=%s: suspending\n", i, modes[i]);
		printf("PL011-TEST %u console_suspend=%s: back, %s\n", i, modes[i],
		       put("/sys/power/state", "mem") ? "error" : "ok");
		sleep(1);
	}
	printf("PL011-TEST done\n");
	sync();
	reboot(RB_POWER_OFF);
	return 0;
}
