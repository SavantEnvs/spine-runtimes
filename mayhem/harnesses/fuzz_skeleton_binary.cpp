// Fuzzes the binary skeleton loader (.skel): SkeletonBinary::readSkeletonData, then poses and
// animates the loaded data (AnimationState, constraints, physics).
#include "fuzz_common.h"
#include "skel_precheck.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	if (size > (1u << 24)) return -1;// readSkeletonData takes an int length
	if (!skelHeaderAccepted(data, size)) return -1;
	NullTextureLoader loader;
	Atlas atlas(kSeedAtlas, (int) strlen(kSeedAtlas), "", &loader);
	SkeletonBinary binary(atlas);
	SkeletonData *skeletonData = binary.readSkeletonData(data, (int) size);
	if (!skeletonData) return 0;
	exerciseSkeletonData(skeletonData);
	delete skeletonData;
	return 0;
}
