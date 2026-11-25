/*
 * venus-snap: capture live display IOSurface (1440x3200 BGRA / b3a8) on venus
 * and write a raw RGB24 PPM file (optionally downsampled by --scale N).
 *
 * Usage: venus-snap [--list] [--id N] [--scale 2] OUT.ppm
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOSurface/IOSurfaceRef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern IOSurfaceRef IOSurfaceLookup(uint32_t csid);

static uint32_t
pick_display_surface(int list_only, uint32_t forced_id)
{
	uint32_t best_id = 0;
	uint32_t best_seed = 0;
	int found_best = 0;

	uint32_t start = forced_id ? forced_id : 1;
	uint32_t end = forced_id ? forced_id : 256;
	for (uint32_t id = start; id <= end; id++) {
		IOSurfaceRef s = IOSurfaceLookup(id);
		if (!s) continue;
		size_t w = IOSurfaceGetWidth(s);
		size_t h = IOSurfaceGetHeight(s);
		OSType fmt = IOSurfaceGetPixelFormat(s);
		size_t planes = IOSurfaceGetPlaneCount(s);
		size_t bpr = planes > 0 ? IOSurfaceGetBytesPerRowOfPlane(s, 0) : IOSurfaceGetBytesPerRow(s);
		uint32_t seed = IOSurfaceGetSeed(s);
		if (list_only && w >= 400 && h >= 400) {
			printf("id=%u %zux%zu fmt=0x%08x planes=%zu bpr=%zu seed=%u\n",
			    id, w, h, (unsigned)fmt, planes, bpr, seed);
		}
		if (forced_id == id || (w == 1440 && h == 3200 && (fmt == 0x42475241u || fmt == 0x62336138u))) {
			if (!found_best || seed >= best_seed) {
				best_id = id;
				best_seed = seed;
				found_best = 1;
			}
		}
		CFRelease(s);
	}
	return best_id;
}

int
main(int argc, char **argv)
{
	int list_only = 0;
	uint32_t forced_id = 0;
	int scale = 2;
	const char *out_path = NULL;

	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--list") == 0) {
			list_only = 1;
		} else if (strcmp(argv[i], "--id") == 0 && i + 1 < argc) {
			forced_id = (uint32_t)strtoul(argv[++i], NULL, 10);
		} else if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
			scale = atoi(argv[++i]);
			if (scale < 1) scale = 1;
			if (scale > 8) scale = 8;
		} else {
			out_path = argv[i];
		}
	}

	uint32_t id = pick_display_surface(list_only, forced_id);
	if (list_only) {
		printf("best_id=%u\n", id);
		return 0;
	}
	if (!out_path) {
		fprintf(stderr, "usage: venus-snap [--list] [--id N] [--scale 2] OUT.ppm\n");
		return 1;
	}
	if (id == 0) {
		fprintf(stderr, "no 1440x3200 display IOSurface found\n");
		return 2;
	}

	IOSurfaceRef s = IOSurfaceLookup(id);
	if (!s) {
		fprintf(stderr, "IOSurfaceLookup(%u) failed\n", id);
		return 3;
	}
	if (IOSurfaceLock(s, kIOSurfaceLockReadOnly, NULL) != 0) {
		CFRelease(s);
		fprintf(stderr, "IOSurfaceLock(%u) failed\n", id);
		return 4;
	}

	size_t w = IOSurfaceGetWidth(s);
	size_t h = IOSurfaceGetHeight(s);
	size_t planes = IOSurfaceGetPlaneCount(s);
	size_t bpr = planes > 0 ? IOSurfaceGetBytesPerRowOfPlane(s, 0) : IOSurfaceGetBytesPerRow(s);
	const uint8_t *base = (const uint8_t *)(planes > 0 ? IOSurfaceGetBaseAddressOfPlane(s, 0) : IOSurfaceGetBaseAddress(s));
	uint32_t seed = IOSurfaceGetSeed(s);

	if (!base || w == 0 || h == 0 || bpr < w * 4) {
		IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL);
		CFRelease(s);
		fprintf(stderr, "invalid surface base/geometry (%zux%zu bpr=%zu)\n", w, h, bpr);
		return 5;
	}

	size_t ow = w / (size_t)scale;
	size_t oh = h / (size_t)scale;
	FILE *fp = fopen(out_path, "wb");
	if (!fp) {
		IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL);
		CFRelease(s);
		perror("fopen");
		return 6;
	}
	fprintf(fp, "P6\n%zu %zu\n255\n", ow, oh);
	uint8_t *rowbuf = (uint8_t *)malloc(ow * 3);
	if (!rowbuf) {
		fclose(fp);
		IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL);
		CFRelease(s);
		return 7;
	}
	for (size_t y = 0; y < oh; y++) {
		const uint8_t *src = base + (y * (size_t)scale) * bpr;
		for (size_t x = 0; x < ow; x++) {
			const uint8_t *px = src + (x * (size_t)scale) * 4;
			/* BGRA -> RGB */
			rowbuf[x * 3 + 0] = px[2];
			rowbuf[x * 3 + 1] = px[1];
			rowbuf[x * 3 + 2] = px[0];
		}
		fwrite(rowbuf, 1, ow * 3, fp);
	}
	free(rowbuf);
	fclose(fp);
	IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL);
	CFRelease(s);
	printf("captured id=%u seed=%u %zux%zu -> %zux%zu (%s)\n", id, seed, w, h, ow, oh, out_path);
	return 0;
}
