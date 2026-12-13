// Fuzzes the texture atlas parser (.atlas): Atlas(const char *data, int length, ...).
#include "fuzz_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	if (size > (1u << 24)) return -1;// Atlas takes an int length
	NullTextureLoader loader;
	Atlas atlas((const char *) data, (int) size, "dir", &loader);
	Array<AtlasRegion *> &regions = atlas.getRegions();
	for (size_t i = 0; i < regions.size() && i < 16; i++) {
		AtlasRegion *found = atlas.findRegion(regions[i]->getName());
		(void) found;
	}
	(void) atlas.getPages().size();
	return 0;
}
