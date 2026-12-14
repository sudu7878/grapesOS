//src/lib/printf.c

//A custom print function that writes character data to a framebuffer. This supports the inbuilt text renderer.

#include "lib/printf.h"
#include "display/text_rend.h"
#include "drivers/video_driver.h"
#include "lib/memcpy.h"
#include <stdarg.h>
#include <stdint.h>

static u32 fg_color = 0x00FFFFFF;
static u32 bg_color = 0x00000000;

// integer glyph spacing and small vertical gap
static int txt_size = 2;
static int char_spacing = 1; // integer spacing
static int vert_spacing = 1;

static inline int char_width_px(void)
{
	return (FONT_W * txt_size) + char_spacing;
}

static inline int line_height_px(void)
{
	return (FONT_H * txt_size) + vert_spacing;
}

// a simple scroll logic NOTE: it uses custom memcpy function, not the inbuilt C one.
static void scroll_up_pixels(int pixels)
{
	if (!video_info.virtual_address || pixels <= 0)
		return;
	u32 pitch = video_info.pitch;
	u32 width = video_info.width;
	u32 height = video_info.height;
	u8 *buf = video_info.virtual_address;

	u32 src_off = (u32)pixels * pitch;
	u32 dst_off = 0;
	u32 copy_bytes = (height * pitch) - src_off;

	memcpy(buf + dst_off, buf + src_off, copy_bytes);

	for (u32 yy = height - (u32)pixels; yy < height; yy++) {
		for (u32 xx = 0; xx < width; xx++) {

			video_draw_px((int)xx, (int)yy, bg_color);
		}
	}
}

void screen_putc(char c)
{
	int cw = char_width_px();
	int lh = line_height_px();

	if (c == '\r' || c == '\n') {
		cursor_x = 0;

		if (c == '\n') {
			cursor_y += lh;

			if (cursor_y + lh > (int)video_info.height) {
				scroll_up_pixels(lh);
				cursor_y -= lh;
				if (cursor_y < 0)
					cursor_y = 0;
			}
		}
		return;
	}

	draw_char(cursor_x, cursor_y, c, fg_color, txt_size);
	cursor_x += cw;

	//warping if we dont have enough space
	if (cursor_x + cw > (int)video_info.width) {
		cursor_x = 0;
		cursor_y += lh;
		if (cursor_y + lh > (int)video_info.height) {
			scroll_up_pixels(lh);
			cursor_y -= lh;
			if (cursor_y < 0)
				cursor_y = 0;
		}
	}
}

void screen_puts(const char *str)
{
	while (*str) {
		screen_putc(*str++);
	}
}

void printf(const char *fmt, ...)
{

	txt_size = 2;
	va_list args;
	va_start(args, fmt);

	while (*fmt) {
		if (*fmt == '\x01') { //white
			fg_color = 0xFFFFFF;
			fmt++;
		} else if (*fmt == '\x02') { //black
			fg_color = 0x000000;
			bg_color = 0xFFFFFF;
			fmt++;
		} else if (*fmt == '\x03') { //red
			fg_color = 0xFF0000;
			fmt++;
		} else if (*fmt == '\x04') { //green
			fg_color = 0x00FF00;
			fmt++;
		} else if (*fmt == '\x05') { //blue
			fg_color = 0x0000FF;
			fmt++;
		} else if (*fmt == '\x06') { //yellow
			fg_color = 0xFFFF00;
			fmt++;
		} else if (*fmt == '\x07') { //cyan
			fg_color = 0x00FFFF;
			fmt++;
		} else if (*fmt == '\x08') { //magenta
			fg_color = 0xFF00FF;
			fmt++;
		} else if (*fmt == '\x09') { //gray
			fg_color = 0x808080;
			fmt++;
		} else if (*fmt == '\x0A') {
			txt_size = 1;
			fmt++;
		} else if (*fmt == '\x0B') {
			txt_size = 2;
			fmt++;
		} else if (*fmt == '\x0C') {
			txt_size = 4;
			fmt++;
		} else if (*fmt == '\x0E') {
			fg_color = 0x00FFFFFF;
			bg_color = 0x00000000;
			fmt++;
		}

		else if (*fmt == '%') {

			fmt++;

			if (*fmt == 'd') {
				int num = va_arg(args, int);
				char buf[12]; /*enough size to represent a 32 bit integer = 12 places including 10 for numbers, \0, and "-".*/
				int i = 0;

				if (num == 0) {
					screen_putc('0'); /*artificially put 0.*/
				} else {
					if (num < 0) {
						screen_putc('-'); /*artificially adding a "-" sign so it represents negative value.*/
						num = -num; /*making the num positive so its easier to work with characters*/
					}
					while (num > 0) {
						buf[i] = (num % 10) + '0'; /*getting the last digit and adding ASCII 48 (0) to get the char value*/
						num /= 10; /*chopping off the last digits so the num acts as a digit counter as well*/
						i++; /*stores the buffer in reverse order of the actual number. so buff[0] = last digit*/
					}
					for (int j = i - 1; j >= 0; j--) { /*now reversing the previous operation so reading from the end to construct the expected order*/
						screen_putc(buf[j]);
					}
				}

			} else if (*fmt == 'x') {
				unsigned int num = va_arg(args, unsigned int);
				screen_puts("0x");
				char buf[9]; /*Only need to convert numerical part to char, so 9 ints.*/
				int i = 0;

				if (num == 0) {
					screen_putc('0'); /*artificially putting zero*/

				} else {
					while (num > 0) {
						int digit = num & 0xF; /*AND operator on num with 0x00001111 which is 15 (16-1). Preserves last 4 bits. Extracting hex binary from the decimal. Similar to num % 10 in decimals*/
						buf[i++] = (digit < 10) ? (digit + '0') : (digit - 10 + 'A'); /*digit less than 10? then js normally add + 48 ASCII (0) ot get int. If not, subtract 10 to get the ASCII starting point and add A ASCII to get the corresponding hex value.*/
						num >>= 4; /*binary shift to right so we divide by 4*4 = 16 as hex values are 16 chars. Chopping off by 16 (dividing). Same as 10 digit decimal*/
					}
					for (int j = i - 1; j >= 0; j--) {
						screen_putc(buf[j]);
					}
				}

			} else if (*fmt == 'c') {
				screen_putc((char)va_arg(args, int));

			} else if (*fmt == 's') {
				char *str = va_arg(args, char *);
				while (*str)
					screen_putc((*str++));

			} else {
				screen_putc(*fmt);
			}

			fmt++;
		} else {
			screen_putc(*fmt++);
		}
	}
	va_end(args);
}
