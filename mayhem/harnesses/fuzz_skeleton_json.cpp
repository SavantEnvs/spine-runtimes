// Fuzzes the JSON skeleton loader (.json): Json parser + SkeletonJson::readSkeletonData, then
// poses and animates the loaded data.
#include "fuzz_common.h"
#include "json_precheck.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	// readSkeletonData takes a NUL-terminated string.
	char *buf = (char *) malloc(size + 1);
	memcpy(buf, data, size);
	buf[size] = 0;
	if (!json_precheck::accepted(buf)) {
		free(buf);
		return -1;
	}
	NullTextureLoader loader;
	Atlas atlas(kSeedAtlas, (int) strlen(kSeedAtlas), "", &loader);
	SkeletonJson json(atlas);
	SkeletonData *skeletonData = json.readSkeletonData(buf);
	free(buf);
	if (!skeletonData) return 0;
	exerciseSkeletonData(skeletonData);
	delete skeletonData;
	return 0;
}
