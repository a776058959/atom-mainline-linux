// SPDX-License-Identifier: GPL-2.0-only
/*
 * Freestanding aarch64 I2C0 read-only diagnostic for atom bring-up.
 *
 * The probe opens /dev/i2c-0 and performs repeated-start register reads from
 * the FocalTech FT3518 address 0x38. It never writes a device register and is
 * intentionally separate from the Android touch driver.
 *
 * Build with:
 *   aarch64-linux-gnu-gcc -nostdlib -static -ffreestanding \
 *       -fno-builtin -fno-stack-protector -O2 -Wall -Wextra -Werror \
 *       -Wl,-e,_start -o i2cprobe tools/i2cprobe.c
 */

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long u64;
typedef long s64;

#define SYS_ioctl 29
#define SYS_openat 56
#define SYS_close 57
#define SYS_write 64
#define SYS_exit_group 94
#define SYS_nanosleep 101

#define AT_FDCWD -100
#define O_RDWR 2

#define I2C_M_RD 0x0001
#define I2C_RDWR 0x0707

#define FT3518_ADDR 0x38

struct i2c_msg {
	u16 addr;
	u16 flags;
	u16 len;
	u8 *buf;
};

struct i2c_rdwr_ioctl_data {
	struct i2c_msg *msgs;
	u32 nmsgs;
};

struct timespec {
	s64 tv_sec;
	s64 tv_nsec;
};

static long sc1(long nr, long a)
{
	register long x8 asm("x8") = nr;
	register long x0 asm("x0") = a;

	asm volatile("svc #0" : "+r"(x0) : "r"(x8) : "memory", "cc");
	return x0;
}

static long sc3(long nr, long a, long b, long c)
{
	register long x8 asm("x8") = nr;
	register long x0 asm("x0") = a;
	register long x1 asm("x1") = b;
	register long x2 asm("x2") = c;

	asm volatile("svc #0"
		     : "+r"(x0)
		     : "r"(x8), "r"(x1), "r"(x2)
		     : "memory", "cc");
	return x0;
}

static long sc6(long nr, long a, long b, long c, long d, long e, long f)
{
	register long x8 asm("x8") = nr;
	register long x0 asm("x0") = a;
	register long x1 asm("x1") = b;
	register long x2 asm("x2") = c;
	register long x3 asm("x3") = d;
	register long x4 asm("x4") = e;
	register long x5 asm("x5") = f;

	asm volatile("svc #0"
		     : "+r"(x0)
		     : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
		     : "memory", "cc");
	return x0;
}

static long sys_open(const char *path)
{
	return sc6(SYS_openat, AT_FDCWD, (long)path, O_RDWR, 0, 0, 0);
}

static long sys_ioctl(long fd, unsigned long request, void *arg)
{
	return sc3(SYS_ioctl, fd, (long)request, (long)arg);
}

static void sys_write(long fd, const void *buf, long count)
{
	sc3(SYS_write, fd, (long)buf, count);
}

static void sys_close(long fd)
{
	sc1(SYS_close, fd);
}

static void sys_exit(long code)
{
	sc1(SYS_exit_group, code);
}

static void sleep_milliseconds(long milliseconds)
{
	struct timespec ts;

	ts.tv_sec = milliseconds / 1000;
	ts.tv_nsec = (milliseconds % 1000) * 1000000;
	sc3(SYS_nanosleep, (long)&ts, 0, 0);
}

static u64 string_len(const char *text)
{
	u64 len = 0;

	while (text[len])
		len++;
	return len;
}

static void out(const char *text)
{
	sys_write(1, text, string_len(text));
}

static void out_hex_byte(const char *label, u8 value)
{
	static const char hex[] = "0123456789abcdef";
	char line[96];
	u64 pos = 0;

	while (label[pos]) {
		line[pos] = label[pos];
		pos++;
	}
	line[pos++] = '0';
	line[pos++] = 'x';
	line[pos++] = hex[(value >> 4) & 0xf];
	line[pos++] = hex[value & 0xf];
	line[pos++] = '\n';
	sys_write(1, line, pos);
}

static void out_dec(const char *label, u64 value)
{
	char digits[32];
	char line[96];
	u64 count = 0;
	u64 pos = 0;
	u64 i;

	while (label[pos]) {
		line[pos] = label[pos];
		pos++;
	}
	if (!value) {
		digits[count++] = '0';
	} else {
		while (value) {
			digits[count++] = '0' + (value % 10);
			value /= 10;
		}
	}
	for (i = count; i > 0; i--)
		line[pos++] = digits[i - 1];
	line[pos++] = '\n';
	sys_write(1, line, pos);
}

static const char *err_name(long ret)
{
	switch (-ret) {
	case 1: return "EPERM";
	case 5: return "EIO";
	case 6: return "ENXIO";
	case 13: return "EACCES";
	case 16: return "EBUSY";
	case 19: return "ENODEV";
	case 22: return "EINVAL";
	case 25: return "ENOTTY";
	case 110: return "ETIMEDOUT";
	default: return "?";
	}
}

static void out_ret(const char *what, long ret)
{
	out(what);
	if (ret < 0) {
		out(" = <err ");
		out(err_name(ret));
		out(">\n");
	} else {
		out_dec(" = ", ret);
	}
}

static long read_register(long fd, u8 reg, u8 *value)
{
	struct i2c_msg msgs[2];
	struct i2c_rdwr_ioctl_data transaction;

	msgs[0].addr = FT3518_ADDR;
	msgs[0].flags = 0;
	msgs[0].len = 1;
	msgs[0].buf = &reg;

	msgs[1].addr = FT3518_ADDR;
	msgs[1].flags = I2C_M_RD;
	msgs[1].len = 1;
	msgs[1].buf = value;

	transaction.msgs = msgs;
	transaction.nmsgs = 2;
	return sys_ioctl(fd, I2C_RDWR, &transaction);
}

static int run(void)
{
	static const struct {
		u8 reg;
		const char *name;
	} registers[] = {
		{ 0xA3, "CHIP_ID" },
		{ 0x9F, "CHIP_ID2" },
		{ 0xA6, "FW_VER" },
		{ 0xA5, "POWER_MODE" },
		{ 0xA8, "VENDOR_ID" },
		{ 0xE3, "MODULE_ID" },
	};
	long fd;
	long ret;
	u32 successful = 0;
	u32 i;
	u32 attempt;

	out("===== i2cprobe begin =====\n");
	fd = sys_open("/dev/i2c-0");
	out_ret("open /dev/i2c-0", fd);
	if (fd < 0)
		return 1;

	/*
	 * LK normally leaves the touch rail valid for Android. Wait briefly for
	 * the controller and any boot-time power sequence, but never touch reset
	 * or write a controller register.
	 */
	for (attempt = 0; attempt < 5; attempt++) {
		u8 probe = 0;

		ret = read_register(fd, 0xA3, &probe);
		if (!ret)
			break;
		sleep_milliseconds(100);
	}
	out_ret("I2C0 0x38 CHIP_ID availability", ret);

	for (i = 0; i < sizeof(registers) / sizeof(registers[0]); i++) {
		u8 value = 0;
		char label[48];
		u32 pos = 0;
		const char *name = registers[i].name;

		while (*name && pos < 32)
			label[pos++] = *name++;
		label[pos++] = ' ';
		label[pos++] = '=';
		label[pos++] = ' ';
		label[pos] = 0;

		ret = read_register(fd, registers[i].reg, &value);
		if (!ret) {
			successful++;
			out_hex_byte(label, value);
		} else {
			out_ret(label, ret);
		}
	}

	out_dec("successful reads=", successful);
	sys_close(fd);
	out("===== i2cprobe end =====\n");
	return successful ? 0 : 1;
}

void _start(void)
{
	sys_exit(run());
}
