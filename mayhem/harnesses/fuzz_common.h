// Shared helpers for the spine-cpp fuzz harnesses (one harness TU per binary).
#pragma once
#include <spine/spine.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// spine-cpp requires the application to provide its extension (see spine-cpp/tests/HeadlessTest.cpp);
// spine-c ships its own in extensions.cpp.
#ifndef FUZZ_SPINE_C
namespace spine {
	SpineExtension *getDefaultExtension() {
		return new DefaultSpineExtension();
	}
}// namespace spine
#endif

using namespace spine;

// Texture loader that loads nothing (no GPU), as in spine-cpp/tests/HeadlessTest.cpp.
class NullTextureLoader : public TextureLoader {
public:
	virtual void load(AtlasPage &page, const String &path) override {
		page.texture = (void *) 1;
		if (page.width == 0) page.width = 1024;
		if (page.height == 0) page.height = 1024;
	}
	virtual void unload(void *texture) override {
	}
};

// A fixed atlas for the skeleton-only targets (the atlas parser has its own target).
static const char kSeedAtlas[] =
		"fuzz.png\n"
		"size: 256,256\n"
		"filter: Linear,Linear\n"
		"head\n"
		"bounds: 0,0,64,64\n"
		"torso\n"
		"bounds: 64,0,64,128\n"
		"rotate: 90\n";

// Pose and animate loaded skeleton data: skins, every animation (capped), mixing, physics.
static void exerciseSkeletonData(SkeletonData *data) {
	Skeleton skeleton(*data);
	Array<Skin *> &skins = data->getSkins();
	for (size_t i = 0; i < skins.size() && i < 4; i++) {
		skeleton.setSkin(skins[i]);
		skeleton.setupPose();
	}
	skeleton.setupPose();
	skeleton.updateWorldTransform(Physics_Update);

	AnimationStateData stateData(*data);
	stateData.setDefaultMix(0.1f);
	AnimationState state(stateData);
	Array<Animation *> &animations = data->getAnimations();
	for (size_t i = 0; i < animations.size() && i < 8; i++) {
		state.setAnimation(0, *animations[i], true);
		if (animations.size() > 1) state.addAnimation(1, *animations[(i + 1) % animations.size()], false, 0);
		for (int f = 0; f < 4; f++) {
			state.update(1 / 30.0f);
			state.apply(skeleton);
			skeleton.update(1 / 30.0f);
			skeleton.updateWorldTransform(Physics_Update);
		}
	}
	state.setEmptyAnimations(0.2f);
	state.update(0.1f);
	state.apply(skeleton);
	skeleton.updateWorldTransform(Physics_Reset);
	float x, y, w, h;
	skeleton.getBounds(x, y, w, h);
}

// SkeletonRenderer reads attachment->getSequence().getRegion(i)->_rendererObject without a null
// check: it is the caller's contract that every region/mesh attachment resolved its atlas region
// (spine-c's drawable has the same contract). AtlasAttachmentLoader leaves a region null when the
// atlas lacks it, so the render target only renders when the contract holds.
static bool allRegionsResolved(SkeletonData *data) {
	Array<Skin *> &skins = data->getSkins();
	for (size_t i = 0; i < skins.size(); i++) {
		Skin::AttachmentMap::Entries entries = skins[i]->getAttachments();
		while (entries.hasNext()) {
			Attachment *a = entries.next()._attachment;
			if (!a) continue;
			Sequence *seq = nullptr;
			if (a->getRTTI().isExactly(RegionAttachment::rtti)) seq = &((RegionAttachment *) a)->getSequence();
			else if (a->getRTTI().isExactly(MeshAttachment::rtti)) seq = &((MeshAttachment *) a)->getSequence();
			if (!seq) continue;
			Array<TextureRegion *> &regions = seq->getRegions();
			for (size_t r = 0; r < regions.size(); r++)
				if (!regions[r]) return false;
		}
	}
	return true;
}

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) {
	Bone::setYDown(false);
	return 0;
}
