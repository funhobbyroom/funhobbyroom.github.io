#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

// --help message template
#define HELP "Usage: %s --to ppm|pgm|pbm [--threshold T] \
[--encoding ascii|binary] [--r R] [--g G] [--b B]\n\n\
Apply retro filters to Netpbm pictures\n\n\
Options:\n\
--to\t\tTarget format ppm|pgm|pbm\n\
--threshold\tT Set threshold to T for converting to pbm\n\
--encoding\tTarget encoding ascii or binary\n\
--r R\t\tSet Red luminosity factor to [0, 1000] - Enter only with pgm|pbm conversion\n\
--g G\t\tSet Green luminosity factor to [0, 1000] - Enter only with pgm|pbm conversion\n\
--b B\t\tSet Blue luminosity factor to [0, 1000] - Enter only with pgm|pbm conversion\n\n\
Examples:\n\
%s --to pbm < NIbin.pgm > NIbin.pbm\n"

#define LOW 0                   // Minimum allowed byte & luminosity value
#define MAX 255                 // Maximum allowed byte value (8-bit depth)
#define MAX_LUM 1000            // Maximum luminosity weight factor

// Default ITU-R BT.601 luminosity weights
#define R 299
#define G 587
#define B 114

// Format and encoding offsets used to compute Netpbm magic numbers (P1-P6)
#define PPM 3                   // P3 (ASCII) / P6 (Binary)
#define PGM 2                   // P2 (ASCII) / P5 (Binary)
#define PBM 1                   // P1 (ASCII) / P4 (Binary)
#define ASCII 0
#define BINARY 3

#define NOT_FOUND -1            // Sentinel value for unparsed CLI options
#define BUF_SIZE 65536          // 64 KB output buffer to minimize printf calls

// Prints CLI usage error message to stderr and terminates with exit code 1
void arg_error(char *prog_name) {
	fprintf(stderr, "Usage: %s --to <ppm|pgm|pbm> [options]\n", prog_name);
	exit(1);
}

// Prints malformed input error message to stderr and terminates with exit code 1
void inp_error(void) {
	fprintf(stderr, "Input error!\n");
	exit(1);
}

// Prints unsupported conversion error message to stderr and terminates with exit code 1
void conv_error(void) {
	fprintf(stderr, "Unsupported conversion\n");
	exit(1);
}

/* Parses a string argument into an integer within [low, up].
 * Exits with arg_error if the string is not a pure valid integer or is out of bounds. */
int get_int_arg(char *arg, int low, int up, char *progname) {
	char *end = NULL;
	long num = strtol(arg, &end, 10);
	if (end == arg || *end != '\0' || num < low || num > up)
		arg_error(progname);
	return (int)num;
}

// Checks for --help flag, prints usage guide to stdout, and exits cleanly
void get_help(char *arg, char *progname) {
	if (!strcmp(arg, "--help")) {
		printf(HELP, progname, progname);
		exit(0);
	}
}

/* Parses --to option and returns target format (PPM, PGM, PBM).
 * Returns NOT_FOUND if arg is not "--to"; exits on missing or invalid value. */
int get_to(char *arg, char *arg_fol, char *progname) {
	if (!strcmp(arg, "--to")) {
		if (arg_fol == NULL)
			arg_error(progname);
		else if (!strcmp(arg_fol, "ppm"))
			return PPM;
		else if (!strcmp(arg_fol, "pgm"))
			return PGM;
		else if (!strcmp(arg_fol, "pbm"))
			return PBM;
		else {
			get_help(arg_fol, progname);
			arg_error(progname);
		}
	}
	return NOT_FOUND;
}

/* Parses --encoding option and returns target encoding offset (ASCII or BINARY).
 * Returns NOT_FOUND if arg is not "--encoding"; exits on missing or invalid value. */
int get_enc(char *arg, char *arg_fol, char *progname) {
	if (!strcmp(arg, "--encoding")) {
		if (arg_fol == NULL)
			arg_error(progname);
		else if (!strcmp(arg_fol, "ascii"))
			return ASCII;
		else if (!strcmp(arg_fol, "binary"))
			return BINARY;
		else {
			get_help(arg_fol, progname);
			arg_error(progname);
		}
	}
	return NOT_FOUND;
}

/* Parses numeric CLI options (--threshold, --r, --g, --b) and validates their range.
 * Returns NOT_FOUND if arg does not match arg_sear. */
int get_num_arg(char *arg, char *arg_fol, char *progname, char *arg_sear) {
	if (!strcmp(arg, arg_sear)) {
		if (arg_fol == NULL)
			arg_error(progname);
		else {
			get_help(arg_fol, progname);
			int upper = (!strcmp(arg, "--threshold") ? MAX : MAX_LUM);
			return get_int_arg(arg_fol, LOW, upper, progname);
		}
	}
	return NOT_FOUND;
}

// Validates logical combinations of parsed command-line arguments
void check_args(int to, int threshold, int r, int g, int b, char *progname) {
	if (to == NOT_FOUND)                                // --to is mandatory
		arg_error(progname);
	if (to != PBM && threshold != NOT_FOUND)            // --threshold applies only to PBM output
		arg_error(progname);
	if (to == PPM && (r != NOT_FOUND || g != NOT_FOUND || b != NOT_FOUND)) // RGB weights invalid for PPM
		arg_error(progname);
	if (to != PPM && !r && !g && !b)                    // At least one RGB weight must be non-zero
		arg_error(progname);
}

/* Reads the input Netpbm magic number (P1-P6) and writes 'P' to stdout.
 * Validates format hierarchy (colorization is disallowed: PBM -> PGM/PPM, PGM -> PPM). */
int magic_inp_num(int to) {
	int ch, from;
	if ((ch = getchar()) != 'P')
		inp_error();
	else
		putchar(ch);

	if ((ch = getchar()) < '1' || ch > '6')
		inp_error();
	else {
		from = ch - '0';
		// Normalize binary formats (4-6) to base format (1-3) and check conversion validity
		if ((from > BINARY ? from - BINARY : from) < to)
			conv_error();
	}
	return from;
}

/* Computes and writes the target magic number digit (1-6) followed by newline.
 * Preserves input encoding unless overridden by --encoding. */
int magic_outp_num(int from, int to, int enc) {
	int ch;
	if (enc != NOT_FOUND)
		to += enc;
	else
		to += (from > BINARY ? BINARY : ASCII);
	putchar('0' + to);

	if (!isspace(ch = getchar()))
		inp_error();
	else
		putchar('\n');
	return to;
}

/* Consumes consecutive whitespace characters from stdin, optionally echoing them.
 * Returns the first non-whitespace character (or EOF). */
int white_spc(int write) {
	int ch;
	while (isspace(ch = getchar()) && ch != EOF)
		if (write)
			putchar(ch);
	return ch;
}

/* Skips Netpbm header comments starting with '#' up to '\n', followed by any whitespace.
 * Returns the next non-whitespace character. */
int comments(int ch, int write) {
	while (ch == '#' && ch != EOF) {
		if (write)
			putchar(ch);
		while ((ch = getchar()) != '\n' && ch != EOF)
			if (write)
				putchar(ch);
		if (write && ch != EOF)
			putchar(ch);

		ch = white_spc(0);
	}
	return ch;
}

/* Reads a non-negative decimal integer from stdin starting with character ch.
 * Expects whitespace (or EOF if allow_eof is set) immediately after digits; returns -1 otherwise. */
long read_num(int ch, int write, int allow_eof) {
	long num = 0;
	while (isdigit(ch)) {
		if (write)
			putchar(ch);
		num = num * 10 + (ch - '0');
		ch = getchar();
	}
	if (ch == EOF)
		return allow_eof ? num : EOF;
	if (!isspace(ch))
		return -1;
	return num;
}

// Ensures a pixel sample value lies within [LOW, max]; exits with inp_error otherwise
int check_byte(int ch, int max) {
	if (ch < LOW || ch > max)
		inp_error();
	return ch;
}

/* Streams pixel data on-the-fly from stdin to stdout, performing format/encoding conversions.
 * Uses precomputed lookup tables and a 64KB buffer for high throughput within < 3MB RAM.
 * Returns total number of pixels processed for EOF validation. */
int pixel(int ch, int from, int max, int to, char to_ascii[][4], int r, int g, int b, int threshold, long w) {
	long pixels_read = 0;
	char buf[BUF_SIZE];                     // Output buffer for fast ASCII printing
	unsigned char ch_buf = 0x00;            // Bit-accumulator for binary PBM (P4) packing/unpacking
	int re = NOT_FOUND, gr = NOT_FOUND, bl = NOT_FOUND, pix_grey = NOT_FOUND, pix_bw = -1;

	// Bytes per row in binary PBM (8 pixels per byte, padded at row end)
	int bytes_per_row = w / 8 + (w % 8 ? 1 : 0);
	int no_bytes = bytes_per_row;
	int bw_pix_wr = bytes_per_row;

	int sum = r + g + b;
	int len = 0;
	buf[0] = '\0';

	// Precompute weighted RGB products to avoid repeated multiplications per pixel
	int r_pcalc[MAX + 1], g_pcalc[MAX + 1], b_pcalc[MAX + 1];
	for (int t = 0; t <= MAX; t++) {
		r_pcalc[t] = r * t;
		g_pcalc[t] = g * t;
		b_pcalc[t] = b * t;
	}

	while (ch != EOF) {
		// --- 1. Decode next pixel (or byte of 8 pixels for P4) from input ---
		if (from == 6) {                        // Binary PPM (P6)
			check_byte(ch, max);
			re = ch;
			check_byte(ch = getchar(), max);
			gr = ch;
			check_byte(ch = getchar(), max);
			bl = ch;
			pixels_read++;
		} else if (from == PPM) {               // ASCII PPM (P3)
			re = read_num(ch, 0, 0);
			ch = white_spc(0);
			check_byte(re, max);
			gr = read_num(ch, 0, 0);
			ch = white_spc(0);
			check_byte(gr, max);
			bl = read_num(ch, 0, 1);
			check_byte(bl, max);
			ch = white_spc(0);
			pixels_read++;
		} else if (from == 5) {                 // Binary PGM (P5)
			check_byte(ch, max);
			pix_grey = ch;
			pixels_read++;
		} else if (from == PGM) {               // ASCII PGM (P2)
			pix_grey = read_num(ch, 0, 1);
			ch = white_spc(0);
			check_byte(pix_grey, max);
			pixels_read++;
		} else if (from == 4) {                 // Binary PBM (P4): 1 byte = up to 8 pixels
			ch_buf = ch;
			pixels_read += 8;
			no_bytes--;
			if (no_bytes == 0) {            // End of row: discount padding bits
				if (w % 8)
					pixels_read -= (8 - w % 8);
				no_bytes = bytes_per_row;
			}
		} else {                                // ASCII PBM (P1)
			pix_bw = read_num(ch, 0, 1);
			ch = white_spc(0);
			check_byte(pix_bw, 1);
			pixels_read++;
		}

		// --- 2. Transform and encode pixel to target format ---
		if (to == 6) {                          // Binary PPM output (P6)
			putchar(re);
			putchar(gr);
			putchar(bl);
		} else if (to == PPM) {                 // ASCII PPM output (P3)
			if (len + 12 >= BUF_SIZE) {     // Flush buffer before overflow
				printf("%s", buf);
				len = 0;
				buf[0] = '\0';
			}
			// Append formatted R, G, B strings from lookup table
			buf[len] = to_ascii[re][0];
			for (int y = 1; y < 3; y++)
				buf[++len] = to_ascii[re][y];
			buf[++len] = ' ';
			for (int y = 0; y < 3; y++)
				buf[++len] = to_ascii[gr][y];
			buf[++len] = ' ';
			for (int y = 0; y < 3; y++)
				buf[++len] = to_ascii[bl][y];
			buf[++len] = ' ';
			buf[++len] = '\0';
		} else {
			// Compute integer luminosity when converting from RGB (PPM)
			if (re != NOT_FOUND && gr != NOT_FOUND && bl != NOT_FOUND)
				pix_grey = (r_pcalc[re] + g_pcalc[gr] + b_pcalc[bl]) / sum;

			if (to == 5) {                  // Binary PGM output (P5)
				putchar(pix_grey);
			} else if (to == PGM) {         // ASCII PGM output (P2)
				if (len + 4 >= BUF_SIZE) {
					printf("%s", buf);
					len = 0;
					buf[0] = '\0';
				}
				buf[len] = to_ascii[pix_grey][0];
				for (int y = 1; y < 3; y++)
					buf[++len] = to_ascii[pix_grey][y];
				buf[++len] = ' ';
				buf[++len] = '\0';
			} else if (to == 4) {           // Binary PBM output (P4)
				if (from == 4) {        // Direct byte copy for P4 -> P4
					putchar(ch_buf);
				} else {                // Pack 8 pixels MSB-first into a single byte
					unsigned char bit;
					if (pix_grey != NOT_FOUND)
						bit = (pix_grey > threshold ? 0x00 : 0x01); // 0=white, 1=black
					else
						bit = (pix_bw == 0 ? 0x00 : 0x01);
					ch_buf = (ch_buf << 1) | bit;
					len++;

					// Emit byte when 8 bits are packed or at the end of a scanline
					if (len == 8 || (pixels_read % w == 0)) {
						if (len < 8) {  // Pad remaining LSBs with 1s (black) per Netpbm spec
							int rem = 8 - len;
							ch_buf = (ch_buf << rem) | ((1U << rem) - 1);
						}
						putchar(ch_buf);
						ch_buf = 0x00;
						len = 0;
					}
				}
			} else {                        // ASCII PBM output (P1)
				if (from == 4) {        // Unpack bits MSB-first from P4 byte
					int rem = 8;
					bw_pix_wr--;
					if (bw_pix_wr == 0) {
						if (w % 8)
							rem = w % 8; // Ignore row-end padding bits
						bw_pix_wr = bytes_per_row;
					}
					if (len + (rem + 1) * 2 + 1 >= BUF_SIZE) {
						printf("%s", buf);
						len = 0;
						buf[0] = '\0';
					}
					unsigned char frm = 0x80;
					while (rem > 0) {
						buf[len] = (ch_buf & frm ? '1' : '0');
						buf[++len] = ' ';
						buf[++len] = '\0';
						rem--;
						frm >>= 1;
					}
				} else {                // Threshold grayscale or copy P1 bit
					if (pix_grey != NOT_FOUND)
						ch_buf = (pix_grey > threshold ? '0' : '1');
					else
						ch_buf = (pix_bw == 0 ? '0' : '1');

					if (len + 2 >= BUF_SIZE) {
						printf("%s", buf);
						len = 0;
						buf[0] = '\0';
					}
					buf[len] = ch_buf;
					buf[++len] = ' ';
					buf[++len] = '\0';
				}
			}
		}

		// Advance to next byte for binary input streams
		if (from > BINARY)
			ch = getchar();
	}

	// Flush any remaining buffered characters for ASCII output formats
	if (to == PPM || to == PGM || to == PBM)
		printf("%s", buf);

	return pixels_read;
}

/* Orchestrates header parsing, validation, and streaming pixel conversion. */
void photo(int to, int enc, int threshold, int r, int g, int b) {
	// Precompute 3-character ASCII representations for all byte values [0..255]
	char to_ascii[256][4];
	for (int i = 0; i < 256; i++) {
		to_ascii[i][0] = (i >= 100 ? '0' + i / 100 : ' ');
		to_ascii[i][1] = (i >= 10 ? '0' + (i / 10) % 10 : ' ');
		to_ascii[i][2] = '0' + i % 10;
		to_ascii[i][3] = '\0';
	}

	// Read and validate magic number; ensure RGB weights are only used with PPM input
	int from = magic_inp_num(to);
	if (from % BINARY && (r != NOT_FOUND || g != NOT_FOUND || b != NOT_FOUND))
		conv_error();
	else if (!(from % BINARY)) {
		r = (r == NOT_FOUND ? R : r);
		g = (g == NOT_FOUND ? G : g);
		b = (b == NOT_FOUND ? B : b);
	}
	to = magic_outp_num(from, to, enc);

	// Skip whitespace and optional comments before dimensions
	int ch = white_spc(0);
	if (ch == EOF)
		inp_error();
	if ((ch = comments(ch, 0)) == EOF)
		inp_error();

	// Read and echo width and height
	long w = read_num(ch, 1, 0);
	if (w <= 0)
		inp_error();
	if ((ch = white_spc(0)) == EOF)
		inp_error();
	putchar(' ');
	long h = read_num(ch, 1, 0);
	if (h <= 0)
		inp_error();
	putchar('\n');

	// Read maxval for PGM/PPM inputs and resolve default/provided threshold for PBM output
	long max = -1;
	if (from % BINARY != PBM) {
		if ((ch = white_spc(0)) == EOF)
			inp_error();
		max = read_num(ch, to % BINARY != PBM, 0);
		if (max <= 0 || max > MAX)
			inp_error();
		if (to % BINARY == PBM) {
			if (threshold == NOT_FOUND)
				threshold = (max + 1) / 2;
			else if (threshold > max)
				inp_error();
		} else
			putchar('\n');
	}

	// Position stream at the first pixel: skip all whitespace for ASCII, or 1 byte for binary
	if (from <= BINARY) {
		if ((ch = white_spc(0)) == EOF)
			inp_error();
	} else
		ch = getchar();

	// Process pixels and verify exact pixel count matches w * h
	long pix_red = pixel(ch, from, max, to, to_ascii, r, g, b, threshold, w);
	if (pix_red != w * h)
		inp_error();
}

int main(int argc, char **argv) {
	char *progname = *argv;
	int to = NOT_FOUND, enc = NOT_FOUND, threshold = NOT_FOUND;
	int r = NOT_FOUND, g = NOT_FOUND, b = NOT_FOUND;

	if (argc == 1)
		arg_error(progname);

	// Parse command-line arguments in any order, rejecting duplicates
	for (int i = 1; i < argc; i++) {
		int tmp;
		get_help(*(argv + i), progname);
		if ((tmp = get_to(*(argv + i), (i + 1 < argc ? *(argv + i + 1) : NULL), progname)) != NOT_FOUND) {
			if (to != NOT_FOUND)
				arg_error(progname);
			to = tmp;
			++i;
			continue;
		}
		if ((tmp = get_enc(*(argv + i), (i + 1 < argc ? *(argv + i + 1) : NULL), progname)) != NOT_FOUND) {
			if (enc != NOT_FOUND)
				arg_error(progname);
			enc = tmp;
			++i;
			continue;
		}
		if ((tmp = get_num_arg(*(argv + i), (i + 1 < argc ? *(argv + i + 1) : NULL), progname, "--threshold")) != NOT_FOUND) {
			if (threshold != NOT_FOUND)
				arg_error(progname);
			threshold = tmp;
			++i;
			continue;
		}
		if ((tmp = get_num_arg(*(argv + i), (i + 1 < argc ? *(argv + i + 1) : NULL), progname, "--r")) != NOT_FOUND) {
			if (r != NOT_FOUND)
				arg_error(progname);
			r = tmp;
			++i;
			continue;
		}
		if ((tmp = get_num_arg(*(argv + i), (i + 1 < argc ? *(argv + i + 1) : NULL), progname, "--g")) != NOT_FOUND) {
			if (g != NOT_FOUND)
				arg_error(progname);
			g = tmp;
			++i;
			continue;
		}
		if ((tmp = get_num_arg(*(argv + i), (i + 1 < argc ? *(argv + i + 1) : NULL), progname, "--b")) != NOT_FOUND) {
			if (b != NOT_FOUND)
				arg_error(progname);
			b = tmp;
			++i;
			continue;
		}
		arg_error(progname);
	}

	check_args(to, threshold, r, g, b, progname);
	photo(to, enc, threshold, r, g, b);

	return 0;
}

