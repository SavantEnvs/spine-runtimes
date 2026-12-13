// Fuzzes an atlas and a skeleton together and renders the result: AtlasAttachmentLoader region
// lookup, Sequence/UV math on attacker regions, SkeletonRenderer, SkeletonClipping, SkeletonBounds.
// Input: u32 little-endian atlas length, atlas bytes, 1 selector byte (even = .skel, odd = .json),
// skeleton bytes.
#include "fuzz_common.h"
#include "json_precheck.h"
#include "skel_precheck.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	if (size < 5) return -1;
	uint32_t atlasLen = data[0] | (data[1] << 8) | (data[2] << 16) | ((uint32_t) data[3] << 24);
	data += 4;
	size -= 4;
	if (atlasLen >= size || size > (1u << 24)) return -1;
	const uint8_t *atlasData = data;
	uint8_t selector = data[atlasLen];
	const uint8_t *skel = data + atlasLen + 1;
	size_t skelLen = size - atlasLen - 1;

	// Each loader's precondition (json_precheck.h, skel_precheck.h) is checked before anything runs.
	char *buf = nullptr;
	if (selector & 1) {
		buf = (char *) malloc(skelLen + 1);
		memcpy(buf, skel, skelLen);
		buf[skelLen] = 0;
		if (!json_precheck::accepted(buf)) {
			free(buf);
			return -1;
		}
	} else if (!skelHeaderAccepted(skel, skelLen)) {
		return -1;
	}

	NullTextureLoader loader;
	Atlas atlas((const char *) atlasData, (int) atlasLen, "", &loader);
	SkeletonData *skeletonData = nullptr;
	if (selector & 1) {
		SkeletonJson json(atlas);
		skeletonData = json.readSkeletonData(buf);
		free(buf);
	} else {
		SkeletonBinary binary(atlas);
		skeletonData = binary.readSkeletonData(skel, (int) skelLen);
	}
	if (!skeletonData) return 0;

	{
		Skeleton skeleton(*skeletonData);
		skeleton.setupPose();
		AnimationStateData stateData(*skeletonData);
		AnimationState state(stateData);
		Array<Animation *> &animations = skeletonData->getAnimations();
		if (animations.size() > 0) state.setAnimation(0, *animations[0], true);
		state.update(1 / 30.0f);
		state.apply(skeleton);
		skeleton.updateWorldTransform(Physics_Update);

		SkeletonBounds bounds;
		bounds.update(skeleton, true);
		float x, y, w, h;
		Array<float> vertexBuffer;
		SkeletonClipping clipping;
		skeleton.getBounds(x, y, w, h, vertexBuffer, &clipping);

		if (allRegionsResolved(skeletonData)) {
			SkeletonRenderer renderer;
			for (RenderCommand *cmd = renderer.render(skeleton); cmd; cmd = cmd->next) {
				(void) cmd->numVertices;
			}
		}
	}
	delete skeletonData;
	return 0;
}
