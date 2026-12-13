// Precondition for SkeletonBinary::readSkeletonData(const unsigned char *, int).
//
// The binary reader only accepts data whose header carries this runtime's version: it reads an
// 8-byte hash and a version string, then returns NULL unless the version starts with
// SPINE_VERSION_STRING (spine-cpp/src/spine/SkeletonBinary.cpp, readSkeletonData). Its DataInput
// (spine-cpp/include/spine/SkeletonBinary.h) never checks `end`, so an input too short to hold that
// fixed header reads past the buffer before the version gate can reject it, and with ASan every
// short input (the fuzzer's first, "\n") stops the run at the same frame. The harness applies the
// library's own version gate first, bounds-checked. The unchecked reads themselves stay reachable:
// any input whose body is truncated after a valid header still overruns in DataInput.
#pragma once
#include <spine/Version.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static bool skelHeaderAccepted(const uint8_t *data, size_t size) {
	size_t pos = 8;// hash (readLong)
	if (size < pos) return false;
	// version string: readInt(true) varint length, then length - 1 bytes
	uint32_t length = 0;
	for (int shift = 0;; shift += 7) {
		if (pos >= size) return false;
		uint8_t b = data[pos++];
		length |= (uint32_t) (b & 0x7F) << shift;
		if (!(b & 0x80) || shift == 28) break;
	}
	if (length == 0) return false;// NULL version: rejected by the gate
	if (length - 1 > size - pos) return false;
	size_t n = strlen(SPINE_VERSION_STRING);
	return length - 1 >= n && memcmp(data + pos, SPINE_VERSION_STRING, n) == 0;
}
