// Fuzzes the spine-c API (spine-c/src/extensions.cpp + generated wrappers over spine-cpp):
// spine_atlas_load_callback, spine_skeleton_data_load_binary/_json and their result/error handling,
// spine_skeleton_drawable_* (animation + render commands) and spine_skin_get_entries.
// Input: u32 little-endian atlas length, atlas bytes, 1 selector byte (even = .skel, odd = .json),
// skeleton bytes.
#define FUZZ_SPINE_C
#include "fuzz_common.h"
#include <spine-c.h>
#include "json_precheck.h"
#include "skel_precheck.h"

static void *texLoad(const char *path) {
	return (void *) 1;
}
static void texUnload(void *texture) {
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	if (size < 5) return -1;
	uint32_t atlasLen = data[0] | (data[1] << 8) | (data[2] << 16) | ((uint32_t) data[3] << 24);
	data += 4;
	size -= 4;
	if (atlasLen >= size || size > (1u << 24)) return -1;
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

	// spine_atlas_load_callback takes a NUL-terminated string.
	char *atlasText = (char *) malloc(atlasLen + 1);
	memcpy(atlasText, data, atlasLen);
	atlasText[atlasLen] = 0;
	spine_atlas_result atlasResult = spine_atlas_load_callback(atlasText, "", texLoad, texUnload);
	free(atlasText);
	if (spine_atlas_result_get_error(atlasResult)) {
		free(buf);
		spine_atlas_result_dispose(atlasResult);
		return 0;
	}
	spine_atlas atlas = spine_atlas_result_get_atlas(atlasResult);

	spine_skeleton_data_result result;
	if (selector & 1) {
		result = spine_skeleton_data_load_json(atlas, buf, "fuzz.json");
		free(buf);
	} else {
		result = spine_skeleton_data_load_binary(atlas, skel, (int32_t) skelLen, "fuzz.skel");
	}
	spine_skeleton_data skeletonData = spine_skeleton_data_result_get_data(result);
	(void) spine_skeleton_data_result_get_error(result);
	if (skeletonData) {
		spine_array_skin skins = spine_skeleton_data_get_skins(skeletonData);
		size_t numSkins = spine_array_skin_size(skins);
		spine_skin *skinBuf = spine_array_skin_buffer(skins);
		for (size_t i = 0; i < numSkins; i++) {
			spine_skin_entries entries = spine_skin_get_entries(skinBuf[i]);
			int32_t n = spine_skin_entries_get_num_entries(entries);
			for (int32_t e = 0; e < n; e++) {
				spine_skin_entry entry = spine_skin_entries_get_entry(entries, e);
				(void) spine_skin_entry_get_slot_index(entry);
				(void) spine_skin_entry_get_name(entry);
				(void) spine_skin_entry_get_attachment(entry);
			}
			spine_skin_entries_dispose(entries);
		}

		spine_skeleton_drawable drawable = spine_skeleton_drawable_create(skeletonData);
		spine_array_animation animations = spine_skeleton_data_get_animations(skeletonData);
		size_t numAnimations = spine_array_animation_size(animations);
		if (numAnimations > 0) {
			spine_animation first = spine_array_animation_buffer(animations)[0];
			spine_animation_state_set_animation_1(spine_skeleton_drawable_get_animation_state(drawable), 0,
												  spine_animation_get_name(first), true);
		}
		// See allRegionsResolved in fuzz_common.h: rendering requires every region to be resolved.
		bool canRender = allRegionsResolved((SkeletonData *) skeletonData);
		for (int f = 0; f < 3; f++) {
			spine_skeleton_drawable_update(drawable, 1 / 30.0f);
			if (canRender) {
				for (spine_render_command cmd = spine_skeleton_drawable_render(drawable); cmd; cmd = spine_render_command_get_next(cmd))
					(void) spine_render_command_get_num_vertices(cmd);
			}
		}
		spine_animation_state_events events = spine_skeleton_drawable_get_animation_state_events(drawable);
		for (int32_t i = 0; i < spine_animation_state_events_get_num_events(events); i++)
			(void) spine_animation_state_events_get_event_type(events, i);
		spine_animation_state_events_reset(events);
		spine_skeleton_drawable_dispose(drawable);
	}
	spine_skeleton_data_result_dispose(result);
	spine_atlas_result_dispose(atlasResult);
	return 0;
}
