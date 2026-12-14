/*
 * MIT License
 *
 * Copyright (c) 2024 Pontus Fuchs <pontus.fuchs@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>

#define DUMP_INPUT 0

static void dump_input(unsigned char *buf, int len)
{
#if DUMP_INPUT
	int i;
	for (i = 0; i < len; i++)
		printf("%02x ", buf[i]);
	printf("\n");
#endif
}

#include <wchar.h>
#include <hidapi.h>

#define MAX_STR 255
#define HIDMSG_SIZE 64

/* Location of unit in messages*/
#define UNIT_OFFSET 4
/* Location of data in messages*/
#define DATA_OFFSET 5
/* Length of data */
#define DATA_LEN 8

#define UNITS_MAX 21
char *units[] = {
	"V AC",	// 0
	"mV AC",
	"V DC",
	"mV DC",
	"Hz",
	"%",
	"Ohm",
	"Ohm",
	"V",
	"u/nF",
	"C",	//10
	"F",
	"uA DC",
	"uA AC",
	"mA DC",
	"mA AC", //15
	"A DC",
	"A AC",
	"?18",
	"?19",
	"NZV",
	"lozV",
};

static int verbose;

static void print_unit(char unit)
{
	if (unit > UNITS_MAX) {
		printf("??? (%d)\n", unit);
		return;
	}
	puts(units[unit]);
}


void print_err(const char *msg)
{
	if (verbose)
		fprintf(stderr, "%s\n", msg);
}

static void mm_main(hid_device *handle, int count, int delay_ms)
{
	int res;
	unsigned char buf[HIDMSG_SIZE];
	int i;
	int samples = 0;
	struct timespec ts;
	struct tm *tm_info;
	char timestamp[32];
	int timeout_ms = 1000;

	while(1) {
		/* Magic values. Captured from UNI-T windows SW */
		buf[0] = 0x6;
		buf[1] = 0xab;
		buf[2] = 0xcd;
		buf[3] = 0x03;
		buf[4] = 0x5e;
		buf[5] = 0x01;
		buf[6] = 0xd9;

		res = hid_write(handle, buf, sizeof(buf));
		if (res != sizeof(buf)) {
			print_err("hid_write failed");
			exit(1);
		}
		clock_gettime(CLOCK_REALTIME, &ts);
		tm_info = localtime(&ts.tv_sec);
		strftime(timestamp, sizeof(timestamp), "%H:%M:%S", tm_info);
		printf("[%s.%03ld] ", timestamp, ts.tv_nsec / 1000000);

		res = hid_read_timeout(handle, buf, sizeof(buf), timeout_ms);
		if (res != sizeof(buf)) {
			printf("hid read timeout\n");
			print_err("hid_read failed");
			goto next_sample;
		}

		dump_input(buf, sizeof(buf));

		/* Data comes as ascii*/
		for (i = 0; i < DATA_LEN;i++) {
			if (!isprint(buf[i+DATA_OFFSET])) {
				printf("Bad data\n");
				goto next_sample;
			}
			putchar(buf[i+DATA_OFFSET]);
		}
		print_unit(buf[UNIT_OFFSET]);
next_sample:
		samples++;
		if (count > 0 && samples >= count)
			break;
		usleep(delay_ms * 1000);
	}
}

int main(int argc, char* argv[])
{
	int res;
	wchar_t wstr[MAX_STR];
	hid_device *handle;
	int i;
	unsigned char unit;
	int count = 0;
	int delay_ms = 1000;
	int opt;

	while ((opt = getopt(argc, argv, "vc:d:")) != -1) {
		switch (opt) {
		case 'v':
			verbose = 1;
			break;
		case 'c':
			count = atoi(optarg);
			break;
		case 'd':
			delay_ms = atoi(optarg);
			break;
		default:
			fprintf(stderr, "Usage: %s [-v] [-c count] [-d delay_ms]\n", argv[0]);
			exit(1);
		}
	}

	res = hid_init();

	handle = hid_open(0x1a86, 0xe429, NULL);
	if (!handle) {
		printf("Unable to open device\n");
		hid_exit();
		exit(1);
	}


	if (verbose) {
		res = hid_get_manufacturer_string(handle, wstr, MAX_STR);
		printf("Manufacturer String: %ls\n", wstr);
		res = hid_get_product_string(handle, wstr, MAX_STR);
		printf("Product String: %ls\n", wstr);
		res = hid_get_serial_number_string(handle, wstr, MAX_STR);
		printf("Serial Number String: (%d) %ls\n", wstr[0], wstr);
		res = hid_get_indexed_string(handle, 1, wstr, MAX_STR);
		printf("Indexed String 1: %ls\n", wstr);
	}

	mm_main(handle, count, delay_ms);

	hid_close(handle);
	res = hid_exit();
	return 0;
}
